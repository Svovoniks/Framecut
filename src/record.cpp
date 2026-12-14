// SPDX-License-Identifier: GPL-2.0-or-later
#include "record.h"
#include "cast.h"
#include <PipeWireSourceStream>
#include <QCoreApplication>
#include <QProcess>
#include <QSocketNotifier>
#include <QTimer>
#include <unistd.h>
#include <csignal>

namespace
{
class Recorder : public QObject
{
    wl_display *display = nullptr;
    zkde_screencast_unstable_v1 *manager = nullptr;
    zkde_screencast_stream_unstable_v1 *cast = nullptr;
    PipeWireSourceStream source;
    QProcess encoder;
    QList<wl_output *> outputs;
    wl_output *selected = nullptr;
    QString displayName;
    QImage frame;
    QTimer tick;
    QTimer watchdog;
    bool stopping = false;
    bool streaming = false;
    QString path, audio;
    QSocketNotifier commands{STDIN_FILENO, QSocketNotifier::Read};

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
        if (version >= 6 && !strcmp(iface, zkde_screencast_unstable_v1_interface.name)) {
            static_cast<Recorder *>(ctx)->manager = static_cast<zkde_screencast_unstable_v1 *>(
                wl_registry_bind(reg, name, &zkde_screencast_unstable_v1_interface, 6));
        }
    }
    static void serial(void *ctx, zkde_screencast_stream_unstable_v1 *, uint32_t hi, uint32_t lo)
    {
        auto self = static_cast<Recorder *>(ctx);
        self->source.setMaxFramerate({30, 1});
        self->source.setAllowDmaBuf(false);
        if (!self->source.createStream((quint64(hi) << 32) | lo, 0))
            self->fail("PipeWire connection failed");
        else
            self->source.setActive(true);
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
    void encode()
    {
        if (frame.isNull() || stopping || encoder.bytesToWrite() > frame.sizeInBytes())
            return;
        if (encoder.write(reinterpret_cast<const char *>(frame.constBits()), frame.sizeInBytes()) < 0)
            fail("Video encoder write failed");
    }
    void receive(const PipeWireFrame &f)
    {
        if (stopping || !f.dataFrame)
            return;
        const auto im = f.dataFrame->toImage();
        if (im.isNull())
            return;
        if (streaming && im.size() != frame.size()) {
            stop();
            return;
        }
        frame = im.format() == QImage::Format_ARGB32 || im.format() == QImage::Format_RGB32
                    ? im.copy()
                    : im.convertToFormat(QImage::Format_RGB32);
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
        args << "-vf" << "pad=ceil(iw/2)*2:ceil(ih/2)*2" << "-c:v" << "libx264" << "-preset" << "veryfast"
             << "-crf" << "19"
             << "-pix_fmt" << "yuv420p" << "-fps_mode" << "vfr" << "-movflags" << "+faststart" << path;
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
        connect(&commands, &QSocketNotifier::activated, this, [this] { stop(); });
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
    int run(QRect r, const QString &outputName)
    {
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
        static const zkde_screencast_stream_unstable_v1_listener callbacks{
            closed, [](void *, auto *, uint32_t) {}, failed, serial};
        if (selected)
            cast = zkde_screencast_unstable_v1_stream_output(manager, selected,
                                                             ZKDE_SCREENCAST_UNSTABLE_V1_POINTER_EMBEDDED);
        else
            cast = zkde_screencast_unstable_v1_stream_region(manager, r.x(), r.y(), r.width(), r.height(), 0,
                                                             ZKDE_SCREENCAST_UNSTABLE_V1_POINTER_EMBEDDED);
        zkde_screencast_stream_unstable_v1_add_listener(cast, &callbacks, this);
        QSocketNotifier events(wl_display_get_fd(display), QSocketNotifier::Read);
        connect(&events, &QSocketNotifier::activated, this, [this] {
            if (wl_display_dispatch(display) < 0)
                fail("Lost Wayland connection");
        });
        wl_display_flush(display);
        watchdog.start(10000);
        return QCoreApplication::exec();
    }
};
} // namespace
int record(const QRect &rect, const QString &audio, const QString &path, const QString &outputName)
{
    signal(SIGPIPE, SIG_IGN);
    Recorder recorder(path, audio);
    return recorder.run(rect, outputName);
}
