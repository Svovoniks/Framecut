// SPDX-License-Identifier: GPL-2.0-or-later
#include "record.h"
#include "clicks.h"
#include "cast.h"
#include <PipeWireSourceStream>
#include <kpipewire_version.h>
#include <QCoreApplication>
#include <QProcess>
#include <QSocketNotifier>
#include <QTimer>
#include <unistd.h>
#include <csignal>
#include <cerrno>

namespace
{
// KPipeWire 6.6 connects by node id. Later versions use the object serial.
#if KPIPEWIRE_VERSION < QT_VERSION_CHECK(6, 7, 0)
constexpr uint32_t castVersion = 5;
#else
constexpr uint32_t castVersion = 6;
#endif

// Fedora's ffmpeg-free has the native MPEG-4 encoder but no libx264.
// Check once in the recorder process, before we start receiving video.
bool supportsX264()
{
    QProcess probe;
    probe.start("/usr/bin/ffmpeg", {"-hide_banner", "-encoders"});
    return probe.waitForFinished(2000) && probe.readAllStandardOutput().contains(" libx264 ");
}

class Recorder : public QObject
{
    const bool useX264 = supportsX264();
    wl_display *display = nullptr;
    zkde_screencast_unstable_v1 *manager = nullptr;
    zkde_screencast_stream_unstable_v1 *cast = nullptr;
    PipeWireSourceStream source;
    QProcess encoder;
    QList<wl_output *> outputs;
    wl_output *selected = nullptr;
    QString displayName;
    bool windowStream = false;
    QRect content;
    QImage frame;
    QTimer tick;
    QTimer watchdog;
    bool stopping = false;
    bool streaming = false;
    QString path, audio;
    QSocketNotifier commands{STDIN_FILENO, QSocketNotifier::Read};
    QSize logicalSize;
    ClickPosition pendingClick;
    size_t received = 0;
    QList<ClickRing> clicks;

    static void global(void *ctx, wl_registry *reg, uint32_t name, const char *iface, uint32_t version)
    {
        auto self = static_cast<Recorder *>(ctx);
        if (!self->displayName.isEmpty() && version >= 4 && !strcmp(iface, wl_output_interface.name)) {
            static const wl_output_listener listener{
                [](void *, wl_output *, int, int, int, int, int, const char *, const char *, int) {},
                [](void *, wl_output *, uint32_t, int, int, int) {},
                [](void *, wl_output *) {},
                [](void *, wl_output *, int) {},
                [](void *data, wl_output *output, const char *name) {
                    auto recorder = static_cast<Recorder *>(data);
                    if (recorder->displayName == QString::fromUtf8(name))
                        recorder->selected = output;
                },
                [](void *, wl_output *, const char *) {}};
            auto output = static_cast<wl_output *>(wl_registry_bind(reg, name, &wl_output_interface, 4));
            self->outputs.append(output);
            wl_output_add_listener(output, &listener, self);
        }
        if (version >= castVersion && !strcmp(iface, zkde_screencast_unstable_v1_interface.name)) {
            static_cast<Recorder *>(ctx)->manager = static_cast<zkde_screencast_unstable_v1 *>(
                wl_registry_bind(reg, name, &zkde_screencast_unstable_v1_interface, castVersion));
        }
    }
    void startSource(auto id)
    {
        source.setMaxFramerate({30, 1});
        source.setAllowDmaBuf(false);
        if (!source.createStream(id, 0))
            fail("PipeWire connection failed");
        else
            source.setActive(true);
    }
    static void created(void *ctx, zkde_screencast_stream_unstable_v1 *, uint32_t node)
    {
        if constexpr (castVersion == 5)
            static_cast<Recorder *>(ctx)->startSource(node);
    }
    static void serial(void *ctx, zkde_screencast_stream_unstable_v1 *, uint32_t hi, uint32_t lo)
    {
        if constexpr (castVersion >= 6)
            static_cast<Recorder *>(ctx)->startSource((quint64(hi) << 32) | lo);
    }
    static void closed(void *ctx, zkde_screencast_stream_unstable_v1 *)
    {
        static_cast<Recorder *>(ctx)->stop();
    }
    static void failed(void *ctx, zkde_screencast_stream_unstable_v1 *, const char *e)
    {
        static_cast<Recorder *>(ctx)->fail(QString::fromUtf8(e));
    }
    void fail(const QString &message)
    {
        qWarning().noquote() << message;
        QCoreApplication::exit(1);
    }
    void stop()
    {
        if (stopping)
            return;
        stopping = true;
        commands.setEnabled(false);
        tick.stop();
        source.setActive(false);
        if (!streaming) {
            fail("Stopped before the first video frame");
            return;
        }
        encoder.closeWriteChannel();
        watchdog.start(10000);
    }
    void readCommand()
    {
        // EOF still stops the recording, including when the effect is unloaded.
        auto data = reinterpret_cast<char *>(&pendingClick);
        const auto count = ::read(STDIN_FILENO, data + received, sizeof(pendingClick) - received);
        if (count <= 0) {
            if (count == 0 || (errno != EINTR && errno != EAGAIN))
                stop();
            return;
        }
        received += count;
        if (received != sizeof(pendingClick))
            return;
        received = 0;
        const QPoint pt(pendingClick.x, pendingClick.y);
        const QSize size(pendingClick.width, pendingClick.height);
        if (streaming && size.isValid() && QRect(QPoint(), size).contains(pt)) {
            if (logicalSize != size) {
                clicks.clear();
                logicalSize = size;
            }
            if (clicks.size() == ClickRing::maxActive)
                clicks.removeFirst();
            clicks.emplaceBack(pt);
        }
    }
    void writeFrame()
    {
        if (encoder.write(reinterpret_cast<const char *>(frame.constBits()), frame.sizeInBytes()) < 0)
            fail("Video encoder write failed");
    }
    void encode()
    {
        if (frame.isNull() || stopping || encoder.bytesToWrite() > frame.sizeInBytes())
            return;
        clicks.removeIf([](const ClickRing &ring) { return ring.expired(); });
        if (clicks.isEmpty())
            return writeFrame();

        // PipeWire can send no new frames on a static desktop. Restore just
        // the touched pixels after queuing the frame, including overlapping rings.
        QTransform scale;
        scale.translate(content.x(), content.y());
        scale.scale(qreal(content.width()) / logicalSize.width(),
                    qreal(content.height()) / logicalSize.height());
        QList<std::pair<QPoint, QImage>> patches;
        for (const auto &click : std::as_const(clicks)) {
            const QRect box = scale.mapRect(click.bounds()).intersected(frame.rect());
            patches.emplaceBack(box.topLeft(), frame.copy(box));
        }
        QPainter p(&frame);
        p.setClipRect(content);
        p.setTransform(scale);
        for (const auto &click : std::as_const(clicks))
            click.paint(p);
        writeFrame();
        p.resetTransform();
        p.setCompositionMode(QPainter::CompositionMode_Source);
        for (const auto &[position, pixels] : std::as_const(patches))
            p.drawImage(position, pixels);
    }
    void receive(const PipeWireFrame &f)
    {
        if (stopping || !f.dataFrame)
            return;
        const auto im = f.dataFrame->toImage();
        if (im.isNull())
            return;
        if (streaming && im.size() != frame.size()) {
            if (!windowStream) {
                stop();
                return;
            }
            // FFmpeg's raw input dimensions are fixed at the first frame.
            // Fit a resized window into that canvas without exposing the desktop.
            QRect fit({}, im.size().scaled(frame.size(), Qt::KeepAspectRatio));
            fit.moveCenter(frame.rect().center());
            if (fit != content)
                clicks.clear();
            content = fit;
            frame.fill(Qt::black);
            QPainter painter(&frame);
            painter.setRenderHint(QPainter::SmoothPixmapTransform);
            painter.drawImage(content, im);
        } else {
            frame = im.format() == QImage::Format_ARGB32 || im.format() == QImage::Format_RGB32
                        ? im.copy()
                        : im.convertToFormat(QImage::Format_RGB32);
            content = frame.rect();
        }
        if (streaming)
            return;
        streaming = true;
        QStringList args = {"-hide_banner",
                            "-nostats",
                            "-loglevel",
                            "error",
                            "-n",
                            "-use_wallclock_as_timestamps",
                            "1",
                            "-f",
                            "rawvideo",
                            "-pixel_format",
                            "bgra",
                            "-video_size",
                            QString("%1x%2").arg(frame.width()).arg(frame.height()),
                            "-framerate",
                            "30",
                            "-i",
                            "pipe:0"};
        if (audio != "off")
            args << "-thread_queue_size" << "256" << "-f" << "pulse" << "-i"
                 << (audio == "system" ? "@DEFAULT_MONITOR@" : "@DEFAULT_SOURCE@") << "-c:a" << "aac" << "-b:a"
                 << "160k" << "-shortest";
        args << "-vf" << "pad=ceil(iw/2)*2:ceil(ih/2)*2" << "-c:v";
        if (useX264)
            args << "libx264" << "-preset" << "veryfast" << "-crf" << "19";
        else
            args << "mpeg4" << "-q:v" << "3";
        args << "-pix_fmt" << "yuv420p" << "-fps_mode" << "vfr" << "-movflags" << "+faststart" << path;
        encoder.setProcessChannelMode(QProcess::ForwardedErrorChannel);
        encoder.start("/usr/bin/ffmpeg", args);
        watchdog.stop();
        puts("recording");
        fflush(stdout);
        encode();
        tick.start(33);
    }

  public:
    Recorder(const QString &output, const QString &mode) : path(output), audio(mode)
    {
        connect(&commands, &QSocketNotifier::activated, this, &Recorder::readCommand);
        connect(&encoder, &QProcess::finished, this, [this](int status, QProcess::ExitStatus how) {
            if (status || how != QProcess::NormalExit || !stopping)
                fail("FFmpeg failed");
            else
                QCoreApplication::quit();
        });
        connect(&encoder, &QProcess::errorOccurred, this, [this](auto) { fail(encoder.errorString()); });
        connect(&source, &PipeWireSourceStream::frameReceived, this, &Recorder::receive);
        connect(&source, &PipeWireSourceStream::stateChanged, this, [this](pw_stream_state s, auto) {
            if (s == PW_STREAM_STATE_ERROR)
                fail(source.error());
        });
        tick.setTimerType(Qt::PreciseTimer);
        connect(&tick, &QTimer::timeout, this, &Recorder::encode);
        connect(&watchdog, &QTimer::timeout, this, [this] { fail("Video stream timed out"); });
    }
    ~Recorder() override
    {
        if (cast)
            zkde_screencast_stream_unstable_v1_close(cast);
        for (auto output : outputs)
            wl_output_release(output);
        if (manager)
            zkde_screencast_unstable_v1_destroy(manager);
        if (display) {
            wl_display_flush(display);
            wl_display_disconnect(display);
        }
    }
    int run(QRect r, const QString &outputName, const QUuid &windowId, bool cursor, QImage &preview)
    {
        windowStream = !windowId.isNull();
        displayName = outputName;
        display = wl_display_connect(nullptr);
        if (!display) {
            qWarning() << "No Wayland display";
            return 1;
        }
        static const wl_registry_listener globals{global, [](void *, wl_registry *, uint32_t) {}};
        auto registry = wl_display_get_registry(display);
        wl_registry_add_listener(registry, &globals, this);
        wl_display_roundtrip(display);
        if (!displayName.isEmpty())
            wl_display_roundtrip(display);
        wl_registry_destroy(registry);
        if (!displayName.isEmpty() && !selected) {
            qWarning() << "Display disappeared";
            return 1;
        }
        if (!manager) {
            qWarning() << "KDE screencast protocol unavailable. Check desktop registration.";
            return 1;
        }
        static const zkde_screencast_stream_unstable_v1_listener callbacks{closed, created, failed, serial};
        const auto pointer =
            cursor ? ZKDE_SCREENCAST_UNSTABLE_V1_POINTER_EMBEDDED : ZKDE_SCREENCAST_UNSTABLE_V1_POINTER_HIDDEN;
        if (windowStream)
            cast =
                zkde_screencast_unstable_v1_stream_window(manager, windowId.toByteArray().constData(), pointer);
        else if (selected)
            cast = zkde_screencast_unstable_v1_stream_output(manager, selected, pointer);
        else
            cast = zkde_screencast_unstable_v1_stream_region(manager, r.x(), r.y(), r.width(), r.height(), 0,
                                                             pointer);
        zkde_screencast_stream_unstable_v1_add_listener(cast, &callbacks, this);
        QSocketNotifier events(wl_display_get_fd(display), QSocketNotifier::Read);
        connect(&events, &QSocketNotifier::activated, this, [this] {
            if (wl_display_dispatch(display) < 0)
                fail("Lost Wayland connection");
        });
        wl_display_flush(display);
        watchdog.start(10000);
        const int result = QCoreApplication::exec();
        if (!result)
            preview = frame;
        return result;
    }
};
} // namespace
int record(const QRect &rect, const QString &audio, const QString &path, const QString &outputName,
           const QUuid &windowId, bool cursor, QImage &preview)
{
    signal(SIGPIPE, SIG_IGN);
    Recorder recorder(path, audio);
    return recorder.run(rect, outputName, windowId, cursor, preview);
}
