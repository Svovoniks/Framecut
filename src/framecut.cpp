// SPDX-License-Identifier: GPL-2.0-or-later
#include "overlay.h"
#include "frozen.h"
#include "screeneffect.h"
#include <effect/quickeffect.h>
#include <core/renderviewport.h>
#include <input_event.h>
#include <pointer_input.h>
#include <cursorsource.h>
#include <KGlobalAccel>
#include <QAction>
#include <QElapsedTimer>
#include <main.h>
#include <scene/scene.h>
#include <utils/filedescriptor.h>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QQuickItem>
#include <QRegion>
#include <QSettings>
#include <QStandardPaths>
#include <QStyleHints>
#include <QTimer>
#include <QUrl>
#include <algorithm>
#include <linux/input-event-codes.h>
#include <optional>
#include <sys/mman.h>
#include <unistd.h>

using namespace KWin;
namespace
{
QString helper()
{
    return QDir::homePath() + "/.local/lib/framecut/framecut";
}
// Share anonymous image data only with the capture helper or editor.
void shareImage(QProcess &process, int fd)
{
    process.setChildProcessModifier([fd] {
        if (dup2(fd, STDIN_FILENO) < 0)
            _exit(1);
    });
}
struct Capture {
    QString path;
    FileDescriptor png;
    bool isEmpty() const { return path.isEmpty() && !png.isValid(); }
};
struct Target {
    QRect box;
    QUuid id;
};

Target thumbnail(QQuickItem *item, QPoint local)
{
    if (!item || !item->isVisible() || item->opacity() <= 0)
        return {};
    const auto children = item->childItems();
    for (auto it = children.crbegin(); it != children.crend(); ++it) {
        auto match = thumbnail(*it, local);
        if (!match.id.isNull())
            return match;
    }
    if (item->inherits("KWin::WindowThumbnailItem") && !item->inherits("KWin::DesktopBackgroundItem")) {
        auto box = item->mapRectToScene(item->boundingRect()).toAlignedRect();
        if (box.contains(local))
            return {box, item->property("wId").toUuid()};
    }
    return {};
}
Target underPointer(QPoint pos)
{
    auto out = effects->screenAt(pos);
    if (!out)
        return {};
    if (auto scene = qobject_cast<QuickSceneEffect *>(effects->activeFullScreenEffect())) {
        auto view = scene->viewForScreen(out);
        if (!view)
            return {};
        const QPoint offset = out->geometry().topLeft();
        auto result = thumbnail(view->rootItem(), pos - offset);
        result.box.translate(offset);
        return result;
    }
    const auto windows = effects->stackingOrder();
    for (auto it = windows.crbegin(); it != windows.crend(); ++it) {
        auto w = *it;
        if (!w->isVisible() || w->isDeleted() || !(w->isNormalWindow() || w->isDialog()))
            continue;
        const auto box = QRectF(w->frameGeometry()).toAlignedRect();
        if (box.contains(pos))
            return {box, w->internalId()};
    }
    return {};
}
QProcessEnvironment environment(int saveTo)
{
    auto env = kwinApp()->processStartupEnvironment();
    env.insert("QT_QPA_PLATFORM", "wayland");
    env.insert("FRAMECUT_SAVE_TO", QStringList{"default", "desktop", "documents", "downloads"}.at(saveTo));
    return env;
}
} // namespace

class Framecut : public ScreenEffect
{
    // Only KWin's global shortcut filter should see the US spelling of a
    // number-row default. If it declines the event (e.g. shortcut inhibition),
    // restore the layout's key before forwarding to effects and clients.
    struct RestoreKey final : InputEventFilter {
        RestoreKey() : InputEventFilter(InputFilterOrder::Effects) {}
        std::optional<QKeyCombination> original;
        QHash<quint32, QKeyCombination> held;
        bool keyboardKey(KeyboardKeyEvent *e) override
        {
            if (original) {
                if (e->state == KeyboardKeyState::Pressed)
                    held.remove(e->nativeScanCode);
                e->key = original->key();
                e->modifiersRelevantForGlobalShortcuts = original->keyboardModifiers();
            }
            return false;
        }
    } restoreKey;

    // Effect already has void pointerMotion() etc. The separate filter lets Overview
    // retain its own grabs and full-screen effect identity throughout the operation.
    struct Filter final : InputEventFilter {
        Framecut &owner;
        QSet<quint32> keys, buttons;
        Filter(Framecut &o) : InputEventFilter(InputFilterOrder::WindowSelector), owner(o) {}
        bool pointerMotion(PointerMotionEvent *e) override
        {
            if (!owner.ui.selecting) {
                owner.passiveMotion(e->position.toPoint());
                return !buttons.isEmpty() && e->buttons != Qt::NoButton;
            }
            owner.motion(e->position.toPoint());
            return true;
        }
        bool pointerButton(PointerButtonEvent *e) override
        {
            if (e->state == PointerButtonState::Released) {
                if (!buttons.remove(e->nativeButton))
                    return false;
                if (e->button == Qt::LeftButton)
                    owner.release(e->position.toPoint());
                return true;
            }
            if (owner.press(e->position.toPoint(), e->button)) {
                buttons.insert(e->nativeButton);
                return true;
            }
            return false;
        }
        bool pointerAxis(PointerAxisEvent *e) override
        {
            auto &ui = owner.ui;
            if (ui.menu != None && ui.maxScroll && e->orientation == Qt::Vertical &&
                ui.popup.contains(e->position.toPoint())) {
                const int dy = qRound(e->deltaV120 ? e->deltaV120 * 52. / 120 : e->delta);
                ui.scroll = qBound(0, ui.scroll + dy, ui.maxScroll);
                ui.menuFocus = ui.itemAt(ui.hit(ui.pointer));
                owner.dismiss.start(120000);
                owner.repaint();
            }
            return ui.selecting;
        }
        bool keyboardKey(KeyboardKeyEvent *e) override
        {
            if (owner.translateShortcut(e))
                return false;
            if (e->state == KeyboardKeyState::Released)
                return keys.remove(e->nativeScanCode);
            if (e->state == KeyboardKeyState::Repeated)
                return keys.contains(e->nativeScanCode);
            if (owner.key(e)) {
                keys.insert(e->nativeScanCode);
                return true;
            }
            return false;
        }
    } filter{*this};
    enum class Command { Desktop, Region, Controls };
    struct Shortcut {
        QAction *action;
        quint32 scanCode;
        QKeyCombination numberRow;
    };
    QList<Shortcut> shortcuts;
    Overlay ui;
    FrozenDesktop desktop;
    QUuid windowId;
    QTimer dismiss, elapsed, hover, countdown;
    QElapsedTimer started;
    ShapeCursorSource pointerShape;
    QProcess job;
    FileDescriptor captureBuffer;
    Capture lastCapture, pendingEdit;
    int hinted = None;
    bool busy = false;
    QPoint anchor;
    QRect before, area;
    QSettings settings{QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) +
                           "/framecut/selection.ini",
                       QSettings::IniFormat};
    QByteArray result;
    bool locked = false;
    bool displayPass = false;

    void repaint() { effects->addRepaintFull(); }
    void cursor()
    {
        // KWin may composite a software cursor *before* this effect. Use the
        // configured theme and hotspot in the final display pass. Keep the
        // normal compositor cursor everywhere outside our interactive UI.
        const QRect passive = ui.passiveBounds();
        const bool draw =
            !locked && (ui.selecting || ui.badgeHeld ||
                        (!passive.isEmpty() && passive.adjusted(-20, -20, 12, 12).contains(ui.pointer)));
        if (draw && ui.shape() != Qt::CrossCursor) {
            pointerShape.setTheme(input()->pointer()->cursorTheme());
            pointerShape.setShape(ui.shape());
            ui.sprite = pointerShape.image();
            ui.hotspot = pointerShape.hotspot();
        }
        if (draw != ui.drawPointer) {
            ui.drawPointer = draw;
            if (draw)
                effects->hideCursor();
            else
                effects->showCursor();
        }
    }
    void updateNoticeTimeout()
    {
        if (ui.status.isEmpty())
            return;
        if (ui.card().contains(ui.pointer))
            dismiss.stop();
        else if (!dismiss.isActive())
            dismiss.start(6000);
    }
    void passiveMotion(QPoint pt)
    {
        const auto bounds = ui.passiveBounds();
        if (bounds.isEmpty())
            return;
        const bool old = ui.drawPointer;
        const auto oldBox = ui.cursorBox();
        ui.pointer = pt;
        if (ui.badgeHeld) {
            const auto delta = pt - anchor;
            if (delta.manhattanLength() >= QGuiApplication::styleHints()->startDragDistance())
                ui.badgeMoved = true;
            if (ui.badgeMoved) {
                if (auto out = effects->screenAt(pt))
                    ui.moveBadge(before.topLeft() + delta, out->geometry());
            }
        }
        updateNoticeTimeout();
        cursor();
        if (old || ui.drawPointer) {
            QRect damage = (bounds | ui.passiveBounds()).adjusted(-26, -26, 26, 26);
            if (old)
                damage |= oldBox.toAlignedRect();
            if (ui.drawPointer)
                damage |= ui.cursorBox().toAlignedRect();
            effects->addRepaint(ScreenRect(damage));
        }
    }
    void showHint(int id)
    {
        if (hinted == id)
            return;
        hover.stop();
        ui.tooltip = None;
        hinted = id;
        if (id >= ScreenShot && id <= Run && ui.menu == None)
            hover.start(420);
    }
    bool freeze() const
    {
        // Window capture needs KWin's isolated client, including covered pixels.
        return ui.selecting && !ui.video() && !ui.window() && !(ui.panel && ui.delay);
    }
    void clear()
    {
        desktop.clear();
        dismiss.stop();
        if (ui.remaining) {
            countdown.stop();
            busy = false;
            ui.remaining = 0;
        }
        showHint(None);
        ui.selecting = ui.panel = ui.dragging = ui.moving = false;
        ui.openMenu(None);
        ui.badgeHeld = ui.badgeMoved = ui.videoNotice = false;
        ui.resizing = {};
        ui.selection = area = {};
        ui.preview = {};
        ui.message = {};
        ui.status.clear();
        lastCapture = {};
        ui.pressed = None;
        cursor();
        repaint();
    }
    void abort()
    {
        pendingEdit = {};
        clear();
        if (ui.recording)
            stop();
    }
    void notice(QString msg, QImage image = {}, Capture capture = {}, bool video = false)
    {
        if (locked || effects->isScreenLocked())
            return;
        ui.pointer = effects->cursorPos().toPoint();
        ui.status = msg;
        ui.preview = image;
        ui.videoNotice = video;
        lastCapture = std::move(capture);
        cursor();
        dismiss.stop();
        updateNoticeTimeout();
        repaint();
    }
    void reveal(const QString &path)
    {
        const QString service = "org.freedesktop.FileManager1";
        auto msg =
            QDBusMessage::createMethodCall(service, "/org/freedesktop/FileManager1", service, "ShowItems");
        msg << QStringList{QUrl::fromLocalFile(path).toString(QUrl::FullyEncoded)} << QString();
        auto call = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg), this);
        connect(call, &QDBusPendingCallWatcher::finished, this, [this, path](QDBusPendingCallWatcher *reply) {
            reply->deleteLater();
            if (!reply->isError() || locked || effects->isScreenLocked())
                return;
            const auto directory = QUrl::fromLocalFile(QFileInfo(path).absolutePath());
            if (!QDesktopServices::openUrl(directory) && !isActive() && !busy)
                notice("Could not open recordings folder");
        });
    }
    void edit()
    {
        if (pendingEdit.isEmpty() || effects->activeFullScreenEffect() || locked || effects->isScreenLocked())
            return;
        QProcess editor;
        editor.setProcessEnvironment(environment(ui.saveTo));
        editor.setProgram(helper());
        if (pendingEdit.png.isValid()) {
            shareImage(editor, pendingEdit.png.get());
            editor.setArguments({"edit", "--clipboard-only"});
        } else
            editor.setArguments({"edit", pendingEdit.path});
        const bool opened = editor.startDetached();
        pendingEdit = {};
        if (!opened)
            notice("Could not open editor");
    }
    void stop()
    {
        if (!ui.recording || ui.finishing)
            return;
        ui.finishing = true;
        ui.clicks.clear();
        ui.badgeHeld = ui.badgeMoved = false;
        cursor();
        elapsed.stop();
        job.closeWriteChannel();
        repaint();
    }
    void finished(bool ok)
    {
        if (!busy)
            return;
        const bool video = ui.recording;
        busy = ui.recording = ui.finishing = false;
        ui.clicks.clear();
        ui.badgeHeld = ui.badgeMoved = false;
        elapsed.stop();
        cursor();
        result += job.readAllStandardOutput();
        auto reply = QJsonDocument::fromJson(result.trimmed().split('\n').last()).object();
        result.clear();
        if (!reply["editable"].toBool())
            captureBuffer.reset();
        Capture capture{reply["path"].toString(), std::move(captureBuffer)};
        const auto copied = reply.value("copied");
        const bool copyFailed = ui.clipboardShot() && !copied.toBool();
        const bool available =
            ui.clipboardShot() ? copied.toBool() || capture.png.isValid() : !capture.path.isEmpty();
        if (!ok || !available) {
            qWarning() << "Framecut:" << job.errorString() << job.readAllStandardError().right(500);
            notice(video                ? "Recording failed · see KWin log"
                   : ui.clipboardShot() ? "Capture failed · nothing copied"
                                        : "Capture failed · see KWin log");
        } else if (ui.enabled(ShowThumbnail) && ui.clipboardShot() && !capture.png.isValid()) {
            notice("Copied · editor unavailable");
        } else if (ui.enabled(ShowThumbnail) || copyFailed) {
            if (copyFailed)
                qWarning() << "Framecut:" << job.readAllStandardError().right(500);
            auto thumb =
                QImage::fromData(QByteArray::fromBase64(reply["preview"].toString().toLatin1()), "PNG");
            const auto status = copyFailed             ? "Copy failed"
                                : video                ? "Recording saved"
                                : ui.clipboardShot()   ? "Copied to clipboard"
                                : copied.isUndefined() ? "Saved"
                                : copied.toBool()      ? "Saved and copied"
                                                       : "Saved only";
            notice(status, thumb, std::move(capture), video);
        }
        repaint();
    }
    void rememberArea()
    {
        if (!ui.enabled(RememberSelection))
            return;
        // Keep the rectangle relative to its main display, even when the
        // palette was opened on another one. Store only completed selections.
        ScreenOutput *owner = nullptr;
        qint64 largest = 0;
        for (auto out : effects->screens()) {
            const auto part = ui.selection.intersected(QRect(out->geometry()));
            const qint64 overlap = qint64(part.width()) * part.height();
            if (overlap > largest) {
                owner = out;
                largest = overlap;
            }
        }
        if (!owner)
            return;
        const QRect bounds = owner->geometry();
        settings.setValue("Output", owner->name());
        settings.setValue("Area", ui.selection.translated(-bounds.topLeft()));
        settings.setValue("Spanning", !bounds.contains(ui.selection));
    }
    void restoreArea()
    {
        const QRect saved = settings.value("Area").toRect();
        if (saved.width() < 2 || saved.height() < 2)
            return;
        const auto output = settings.value("Output").toString();
        QRegion visible;
        bool found = false;
        for (auto out : effects->screens()) {
            const QRect bounds = out->geometry();
            visible |= bounds;
            if (out->name() == output) {
                ui.host = bounds;
                found = true;
            }
        }
        // Keep cross-display selections intact while the layout permits it.
        // After an unplug or resize, fit the rectangle onto the available
        // display without replacing its stored coordinates on mere opening.
        if (found && settings.value("Spanning").toBool()) {
            const auto global = saved.translated(ui.host.topLeft());
            // Uneven displays can leave a gap inside a valid selection.
            if (visible.intersected(global).boundingRect() == global) {
                area = global;
                return;
            }
        }
        const QSize size = saved.size().boundedTo(ui.host.size());
        const QPoint offset(qBound(0, saved.x(), ui.host.width() - size.width()),
                            qBound(0, saved.y(), ui.host.height() - size.height()));
        area = QRect(ui.host.topLeft() + offset, size);
    }
    bool prepareFrame(const QImage &image)
    {
        FileDescriptor frame(memfd_create("framecut", MFD_CLOEXEC));
        QFile file;
        if (!frame.isValid() || !file.open(frame.get(), QIODevice::ReadWrite | QIODevice::Unbuffered) ||
            file.write(reinterpret_cast<const char *>(image.constBits()), image.sizeInBytes()) !=
                image.sizeInBytes() ||
            !file.seek(0))
            return false;
        captureBuffer = std::move(frame);
        return true;
    }
    void commit()
    {
        const QRect box = ui.selection;
        if (!ui.selecting || box.width() < 2 || box.height() < 2 || busy || effects->isScreenLocked())
            return;
        if (ui.window() && windowId.isNull())
            return;
        if (ui.panel && ui.region())
            rememberArea();
        const bool video = ui.video();
        const auto audio = QStringList{"off", "mic", "system"}.at(ui.audio);
        QStringList args{video ? "record" : "shot",
                         QString::number(box.x()),
                         QString::number(box.y()),
                         QString::number(box.width()),
                         QString::number(box.height()),
                         video ? audio : (ui.mode == WindowShot ? windowId.toString() : QString("-"))};
        if (ui.mode == RecordWindow)
            args << "--window" << windowId.toString();
        // Whole displays have exact physical extents. Reconstructing them from
        // rounded logical extents can add a row at 165% scale.
        if (ui.mode == ScreenShot || ui.mode == RecordDisplay) {
            for (auto out : effects->screens()) {
                if (QRect(out->geometry()) == box) {
                    args << out->name();
                    break;
                }
            }
        }
        if (!video && ui.enabled(ShotCursor))
            args << "--show-cursor";
        // A direct shortcut or a release before the first paint has no
        // selector frame yet. Keep the ScreenShot2 request in that case.
        if (freeze()) {
            const auto image = desktop.crop(box, ui.mode == ScreenShot, ui.enabled(ShotCursor));
            if (!image.isNull() && prepareFrame(image))
                args = {"frozen", QString::number(image.width()), QString::number(image.height())};
        }
        if (ui.clipboardShot())
            args << "--clipboard-only";
        else if (!video && !ui.enabled(CopyShots))
            args << "--no-copy";
        if (video && !ui.enabled(VideoCursor))
            args << "--hide-cursor";
        // Keep feedback on the captured display if the user moved to a
        // different monitor after opening the palette.
        for (auto out : effects->screens()) {
            const QRect screen = out->geometry();
            if (screen.contains(box)) {
                ui.host = screen;
                break;
            }
        }
        const int delay = ui.panel ? ui.delay : 0;
        clear();
        busy = true;
        ui.clickArea = video ? box : QRect();
        job.setProcessEnvironment(environment(ui.saveTo));
        job.setProgram(helper());
        job.setArguments(args);
        ui.badgeOffset = {};
        ui.badgeExclusion = {};
        if (delay) {
            ui.remaining = delay;
            cursor();
            countdown.start(1000);
        } else
            startCapture();
    }
    // KWin 6.3 copies the composited framebuffer for output and region
    // streams. Window streams always render just the selected client.
    bool streamIncludesOverlay() const
    {
#ifdef FRAMECUT_KWIN_6_3
        return ui.mode == RecordDisplay || ui.mode == RecordRegion;
#else
        return false;
#endif
    }
    void startCapture()
    {
        if (ui.mode == RecordWindow) {
            // The target may have closed while the countdown ran.
            const auto *window = effects->findWindow(windowId);
            if (!window || window->isDeleted()) {
                busy = false;
                notice("Selected window closed");
                return;
            }
        }
        ui.recording = ui.video();
        if (streamIncludesOverlay()) {
            QList<QRect> screens{ui.host};
            for (auto *out : effects->screens()) {
                if (out->geometry() != ui.host)
                    screens.append(out->geometry());
            }
            ui.placeBadgeOutside(ui.clickArea, screens);
        }
        ui.seconds = -1;
        cursor();
        repaint();
        job.setChildProcessModifier({});
        // Retain an editable PNG until transfer succeeds, even if success
        // thumbnails are disabled. A failed copy can then be retried in Edit.
        if (ui.clipboardShot()) {
            if (!captureBuffer.isValid())
                captureBuffer = FileDescriptor(memfd_create("framecut", MFD_CLOEXEC));
            if (captureBuffer.isValid())
                job.setArguments(job.arguments() << "--keep-for-edit");
        }
        if (captureBuffer.isValid())
            shareImage(job, captureBuffer.get());
        job.start();
    }
    void target()
    {
        if (ui.window()) {
            const auto hit = underPointer(ui.pointer);
            windowId = hit.id;
            ui.selection = hit.box;
        } else if (!ui.region()) {
            if (auto out = effects->screenAt(ui.pointer))
                ui.selection = out->geometry();
        }
    }
    void mode(Mode m, bool remember = true)
    {
        if (ui.region() && ui.valid())
            area = ui.selection;
        ui.mode = m;
        if (!freeze())
            desktop.clear();
        if (ui.panel && remember && ui.enabled(RememberSelection))
            settings.setValue("Mode", int(m));
        ui.dragging = ui.moving = false;
        ui.openMenu(None);
        ui.resizing = {};
        ui.selection = {};
        windowId = {};
        showHint(None);
        if (ui.panel && ui.region()) {
            if (area.isEmpty()) {
                const int x = ui.host.width() / 5, y = ui.host.height() / 5;
                area = ui.host.adjusted(x, y, -x, -qMax(qMin(172, ui.host.height() / 3), y));
            }
            ui.selection = area;
        } else if (!ui.window() || ui.hit(ui.pointer) == None)
            target();
        cursor();
        repaint();
    }
    void setMenu(Control menu)
    {
        showHint(None);
        ui.openMenu(menu);
        cursor();
        repaint();
    }
    void toggleMenu(Control menu) { setMenu(ui.menu == menu ? None : menu); }
    void chooseItem(int index)
    {
        if (index < 0 || index >= ui.items.size())
            return;
        const auto id = ui.items.at(index).id;
        if (id >= SaveDefault && id <= SaveClipboard) {
            // Clipboard Only overrides the folder for screenshots, never for recordings.
            if (!ui.video()) {
                ui.clipboardOnly = id == SaveClipboard;
                settings.setValue("ClipboardOnly", ui.clipboardOnly);
            }
            if (id != SaveClipboard) {
                ui.saveTo = id - SaveDefault;
                settings.setValue("SaveTo", ui.saveTo);
            }
            setMenu(None);
        } else if (id >= TimerOff && id <= Timer10) {
            ui.delay = (id - TimerOff) * 5;
            if (!freeze())
                desktop.clear();
            settings.setValue("Timer", ui.delay);
            setMenu(None);
        } else if (id >= AudioOff && id <= SystemAudio) {
            ui.audio = id - AudioOff;
            setMenu(None);
        } else {
            auto &option = ui.options[id - CopyShots];
            option.enabled = !option.enabled;
            settings.setValue(option.key, option.enabled);
            if (id == RememberSelection && option.enabled) {
                settings.setValue("Mode", int(ui.mode));
                if (ui.region() && ui.valid())
                    rememberArea();
            }
            ui.menuTile = {};
            repaint();
        }
        if (ui.enabled(RememberAudio))
            settings.setValue("Audio", ui.audio);
        else
            settings.remove("Audio");
    }
    void addShortcut(const QString &id, const QString &label, Command command, quint32 scanCode, Qt::Key symbol,
                     Qt::Key function)
    {
        auto action = new QAction(label, this);
        action->setObjectName(id);
        action->setProperty("componentName", QStringLiteral("framecut"));
        action->setProperty("componentDisplayName", QStringLiteral("Framecut"));
        action->setAutoRepeat(false);
        connect(action, &QAction::triggered, this, [this, command] { begin(command); });
        // KWin and the KDE shortcut recorder consume Shift when it produces a
        // symbol. On the US layout Alt+Shift+5 is stored and matched as Alt+%.
        const auto numberRow = Qt::ALT | symbol;
        const QList<QKeySequence> defaults{numberRow, Qt::META | Qt::SHIFT | function};
        // Keep both defaults visible in Settings, but avoid enabling a key
        // already claimed by another component on first registration.
        QList<QKeySequence> available;
        for (const auto &sequence : defaults) {
            if (KGlobalAccel::isGlobalShortcutAvailable(sequence))
                available.append(sequence);
        }
        // Autoload the user's choices, including an explicitly empty list.
        auto accel = KGlobalAccel::self();
        if (!accel->setDefaultShortcut(action, defaults) || !accel->setShortcut(action, available))
            qWarning() << "Framecut: could not register shortcut" << id;
        shortcuts.append({action, scanCode, numberRow});
    }
    std::optional<QKeyCombination> numberRowShortcut(quint32 scanCode, QKeyCombination key) const
    {
        const auto accel = KGlobalAccel::self();
        for (const auto &target : shortcuts) {
            if (target.scanCode != scanCode || target.numberRow == key ||
                !accel->shortcut(target.action).contains(target.numberRow))
                continue;
            // An explicit binding for the local symbol wins. Another Framecut
            // default can occupy it too (Shift+4 is % on Russian Macintosh).
            const bool otherDefault = std::any_of(shortcuts.cbegin(), shortcuts.cend(), [&](const auto &s) {
                return s.numberRow == key && accel->shortcut(s.action).contains(key);
            });
            if (otherDefault || KGlobalAccel::isGlobalShortcutAvailable(key))
                return target.numberRow;
        }
        return std::nullopt;
    }
    bool translateShortcut(KeyboardKeyEvent *e)
    {
        restoreKey.original.reset();
        const auto code = e->nativeScanCode;
        if (code < KEY_3 || code > KEY_5 || locked || effects->isScreenLocked())
            return false;
        // Resolve conflicts once per press. Keep the same key through repeats
        // and release even if the layout or modifiers change in the meantime.
        const QKeyCombination key(e->modifiersRelevantForGlobalShortcuts, e->key);
        auto &held = restoreKey.held;
        if (e->state == KeyboardKeyState::Pressed) {
            held.remove(code);
            if (e->modifiers != (Qt::AltModifier | Qt::ShiftModifier))
                return false;
            if (auto target = numberRowShortcut(code, key))
                held.insert(code, *target);
        }
        const auto it = held.constFind(code);
        if (it == held.cend())
            return false;
        restoreKey.original = key;
        e->key = it->key();
        e->modifiersRelevantForGlobalShortcuts = it->keyboardModifiers();
        if (e->state == KeyboardKeyState::Released)
            held.remove(code);
        return true;
    }
    void begin(Command command)
    {
        if (locked || effects->isScreenLocked())
            return;
        if (busy) {
            if (ui.remaining && command == Command::Controls)
                clear();
            else if (ui.recording && command == Command::Controls)
                stop();
            return;
        }
        if (input()->qtButtonStates() != Qt::NoButton)
            return;
        clear();
        pendingEdit = {};
        ui.pointer = effects->cursorPos().toPoint();
        auto out = effects->screenAt(ui.pointer);
        if (!out)
            return;
        ui.host = out->geometry();
        ui.selecting = true;
        if (command == Command::Desktop) {
            ui.mode = ScreenShot;
            ui.selection = effects->virtualScreenGeometry();
            commit();
            return;
        }
        ui.panel = command == Command::Controls;
        ui.audio = 0;
        if (ui.panel) {
            bool ok;
            const int last = settings.value("Mode").toInt(&ok);
            const auto initial = ui.enabled(RememberSelection) && ok && last >= ScreenShot && last < ModeCount
                                     ? Mode(last)
                                     : RegionShot;
            const int audio = settings.value("Audio").toInt();
            if (ui.enabled(RememberAudio) && audio >= 0 && audio <= 2)
                ui.audio = audio;
            if (ui.enabled(RememberSelection))
                restoreArea();
            if (initial != RegionShot && initial != RecordRegion)
                ui.host = out->geometry();
            mode(initial, false);
            ui.positionPanel();
            cursor();
        } else
            mode(RegionShot);
        dismiss.start(120000);
    }
    bool key(KeyboardKeyEvent *e)
    {
        if (locked || effects->isScreenLocked())
            return false;
        if (ui.selecting) {
            // Our modal selection filter runs before KWin's global shortcuts.
            // Let KDE dispatch the user's current bindings even in this mode.
            const QKeySequence key(e->modifiersRelevantForGlobalShortcuts | e->key);
            for (const auto &shortcut : std::as_const(shortcuts)) {
                if (KGlobalAccel::self()->shortcut(shortcut.action).contains(key))
                    return false;
            }
        }
        if (ui.panel && !ui.dragging && ui.pressed == None &&
            (e->key == Qt::Key_O || (ui.video() && e->key == Qt::Key_A))) {
            dismiss.start(120000);
            toggleMenu(e->key == Qt::Key_O ? OptionsMenu : AudioMenu);
            return true;
        }
        if (ui.menu != None) {
            dismiss.start(120000);
            const int count = ui.items.size();
            switch (e->key) {
            case Qt::Key_Up:
            case Qt::Key_Backtab:
                ui.focusItem(ui.menuFocus <= 0 ? count - 1 : ui.menuFocus - 1);
                break;
            case Qt::Key_Down:
            case Qt::Key_Tab:
                ui.focusItem((ui.menuFocus + 1) % count);
                break;
            case Qt::Key_Return:
            case Qt::Key_Enter:
            case Qt::Key_Space:
                chooseItem(ui.menuFocus);
                break;
            case Qt::Key_Escape:
                setMenu(None);
                break;
            default:
                break;
            }
            repaint();
            return true;
        }
        if (e->key == Qt::Key_Escape) {
            if (ui.recording) {
                stop();
                return true;
            }
            if (ui.selecting || ui.remaining) {
                clear();
                return true;
            }
        }
        if (!ui.selecting)
            return false;
        dismiss.start(120000);
        if (ui.dragging || ui.pressed != None)
            return true;
        if (e->key == Qt::Key_Space)
            mode(ui.video() ? (ui.window() ? RecordRegion : RecordWindow)
                            : (ui.window() ? RegionShot : WindowShot));
        if (e->key == Qt::Key_Enter || e->key == Qt::Key_Return)
            commit();
        if (ui.panel && (e->key == Qt::Key_Tab || e->key == Qt::Key_Backtab)) {
            const bool back = e->key == Qt::Key_Backtab || e->modifiers.testFlag(Qt::ShiftModifier);
            mode(modeOrder[(modeSlot(ui.mode) + (back ? ModeCount - 1 : 1)) % ModeCount]);
        }
        return true;
    }
    void motion(QPoint pt)
    {
        if (ui.pointer != pt)
            dismiss.start(120000);
        ui.pointer = pt;
        const int hit = ui.hit(pt);
        if (ui.dragging) {
            if (ui.moving) {
                auto r = before.translated(pt - anchor);
                QRect bounds = effects->virtualScreenGeometry();
                r.moveLeft(qBound(bounds.left(), r.left(), bounds.right() - r.width() + 1));
                r.moveTop(qBound(bounds.top(), r.top(), bounds.bottom() - r.height() + 1));
                ui.selection = r;
            } else if (ui.resizing) {
                // Use exclusive far edges. A click without movement on the
                // outline must not add or remove a pixel at fractional scale.
                QRectF box(before);
                const auto delta = pt - anchor;
                if (ui.resizing.testFlag(Qt::LeftEdge))
                    box.setLeft(box.left() + delta.x());
                if (ui.resizing.testFlag(Qt::RightEdge))
                    box.setRight(box.right() + delta.x());
                if (ui.resizing.testFlag(Qt::TopEdge))
                    box.setTop(box.top() + delta.y());
                if (ui.resizing.testFlag(Qt::BottomEdge))
                    box.setBottom(box.bottom() + delta.y());
                ui.selection = box.normalized().toRect().intersected(QRect(effects->virtualScreenGeometry()));
            } else
                ui.selection = QRectF(anchor, pt).normalized().toRect();
        } else if (ui.menu != None) {
            ui.menuFocus = ui.itemAt(hit);
        } else if (ui.pressed == None) {
            if (hit == None)
                target();
            showHint(hit);
        }
        cursor();
        repaint();
    }
    void showClick(QPoint pt)
    {
        if (ui.mode == RecordWindow) {
            auto *window = effects->findWindow(windowId);
            if (!window || window->isDeleted() || effects->activeFullScreenEffect() ||
                input()->pointer()->focus() != window->window())
                return;
#ifdef FRAMECUT_KWIN_6_3
            ui.clickArea = window->clientGeometry().toAlignedRect();
#else
            ui.clickArea = QRectF(window->frameGeometry()).toAlignedRect();
#endif
        }
        if (!ui.clickArea.contains(pt) || job.bytesToWrite() >= 1024)
            return;
        const auto local = pt - ui.clickArea.topLeft();
        const ClickPosition click{local.x(), local.y(), ui.clickArea.width(), ui.clickArea.height()};
        // A composited stream already includes the live ring.
        if (!streamIncludesOverlay())
            job.write(reinterpret_cast<const char *>(&click), sizeof(click));
        if (ui.clicks.size() == ClickRing::maxActive) {
            effects->addRepaint(ScreenRect(ui.clicks.front().bounds()));
            ui.clicks.removeFirst();
        }
        ui.clicks.emplaceBack(pt);
        effects->addRepaint(ScreenRect(ui.clicks.back().bounds()));
        if (ui.clicks.size() == 1)
            elapsed.setInterval(33);
    }
    bool press(QPoint pt, Qt::MouseButton button)
    {
        if (locked || effects->isScreenLocked())
            return false;
        if (!ui.selecting) {
            if (ui.remaining && ui.badge().contains(pt) && button == Qt::LeftButton) {
                clear();
                return true;
            }
            if (ui.recording && ui.badge().contains(pt) && button == Qt::LeftButton) {
                if (!ui.finishing) {
                    ui.badgeHeld = true;
                    anchor = pt;
                    before = ui.badge();
                    passiveMotion(pt);
                }
                return true;
            }
            if (ui.recording && !ui.finishing && ui.seconds >= 0 && ui.enabled(ShowClicks) &&
                !ui.badge().contains(pt))
                showClick(pt);
            if (!ui.status.isEmpty() && ui.card().contains(pt)) {
                if (ui.videoNotice && button == Qt::LeftButton) {
                    const auto path = lastCapture.path;
                    const bool folder = ui.cardAction().contains(pt);
                    clear();
                    if (folder)
                        reveal(path);
                    else if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
                        notice("Could not open recording");
                    return true;
                }
                if (button == Qt::LeftButton)
                    pendingEdit = std::move(lastCapture);
                clear();
                if (!pendingEdit.isEmpty() && effects->activeFullScreenEffect())
                    notice("Editor opens when you leave Overview");
                else
                    edit();
                return true;
            }
            return false;
        }
        if (button == Qt::RightButton) {
            clear();
            return true;
        }
        if (button != Qt::LeftButton)
            return true;
        motion(pt);
        showHint(None);
        ui.pressed = ui.hit(pt);
        if (ui.menu != None && ui.pressed != Options && !ui.popup.contains(pt)) {
            // Consuming this pair prevents a menu dismissal from starting a recording.
            ui.pressed = Background;
            setMenu(None);
            return true;
        }
        if (ui.pressed != None || !ui.region())
            return true;
        before = ui.selection;
        ui.resizing = ui.edges(pt);
        ui.moving = !ui.resizing && before.contains(pt);
        ui.dragging = true;
        anchor = pt;
        if (!ui.resizing && !ui.moving)
            ui.selection = {};
        cursor();
        return true;
    }
    void release(QPoint pt)
    {
        if (ui.badgeHeld) {
            passiveMotion(pt);
            const bool clicked = !ui.badgeMoved && ui.badge().contains(pt);
            ui.badgeHeld = ui.badgeMoved = false;
            cursor();
            if (clicked)
                stop();
            return;
        }
        if (!ui.selecting)
            return;
        motion(pt);
        const bool dragged = ui.dragging;
        ui.dragging = ui.moving = false;
        ui.resizing = {};
        const int choice = std::exchange(ui.pressed, None);
        if (dragged && ui.panel) {
            if (!ui.valid())
                ui.selection = before;
            else if (ui.selection != before)
                rememberArea();
            ui.positionPanel();
        }
        cursor();
        if (choice != None) {
            if (choice != ui.hit(pt))
                return;
            if (choice < ModeCount)
                mode(Mode(choice));
            else if (choice == Close)
                clear();
            else if (choice == Run)
                commit();
            else if (choice == Options)
                toggleMenu(OptionsMenu);
            else if (ui.menu != None)
                chooseItem(ui.itemAt(choice));
        } else if ((!ui.panel || !ui.region()) && ui.hit(pt) == None)
            commit();
    }

  public:
    QString debug(const QString &parameter) const override
    {
        if (parameter == "busy")
            return busy || !pendingEdit.isEmpty() || !filter.buttons.isEmpty() || !filter.keys.isEmpty()
                       ? QStringLiteral("true")
                       : QStringLiteral("false");
        if (parameter == "version")
            return QStringLiteral(FRAMECUT_VERSION);
        return Effect::debug(parameter);
    }
    Framecut()
    {
        for (auto &option : ui.options)
            option.enabled = settings.value(option.key, option.enabled).toBool();
        ui.clipboardOnly = settings.value("ClipboardOnly", false).toBool();
        const int folder = settings.value("SaveTo").toInt();
        if (folder >= 0 && folder <= SaveDownloads - SaveDefault)
            ui.saveTo = folder;
        const int delay = settings.value("Timer").toInt();
        if (delay == 5 || delay == 10)
            ui.delay = delay;
        countdown.setTimerType(Qt::PreciseTimer);
        connect(&countdown, &QTimer::timeout, this, [this] {
            if (locked || effects->isScreenLocked()) {
                clear();
                return;
            }
            if (--ui.remaining == 0) {
                countdown.stop();
                startCapture();
            } else
                repaint();
        });
        hover.setSingleShot(true);
        connect(&hover, &QTimer::timeout, this, [this] {
            if (ui.selecting && ui.panel && ui.menu == None && hinted == ui.hit(ui.pointer)) {
                ui.tooltip = hinted;
                repaint();
            }
        });
        dismiss.setSingleShot(true);
        connect(&dismiss, &QTimer::timeout, this, &Framecut::clear);
        connect(&elapsed, &QTimer::timeout, this, [this] {
            if (!ui.clicks.isEmpty()) {
                // Invalidate the final frame too, so no ring remains on a static desktop.
                for (const auto &click : std::as_const(ui.clicks))
                    effects->addRepaint(ScreenRect(click.bounds()));
                ui.clicks.removeIf([](const ClickRing &ring) { return ring.expired(); });
                if (ui.clicks.isEmpty())
                    elapsed.setInterval(250);
            }
            const int seconds = started.elapsed() / 1000;
            if (ui.seconds != seconds) {
                ui.seconds = seconds;
                if (!ui.badge().isEmpty())
                    effects->addRepaint(ScreenRect(ui.badge().adjusted(-26, -26, 26, 26)));
            }
        });
        connect(&job, &QProcess::finished, this,
                [this](int code, QProcess::ExitStatus how) { finished(!code && how == QProcess::NormalExit); });
        connect(&job, &QProcess::errorOccurred, this, [this](auto err) {
            if (err == QProcess::FailedToStart)
                finished(false);
        });
        connect(&job, &QProcess::readyReadStandardOutput, this, [this] {
            result += job.readAllStandardOutput();
            if (ui.recording && !ui.finishing && ui.seconds < 0 && result.startsWith("recording\n")) {
                started.start();
                ui.seconds = 0;
                elapsed.start(250);
                repaint();
            }
        });
        connect(effects, &EffectsHandler::screenAboutToLock, this, [this] {
            locked = true;
            abort();
        });
        connect(effects, &EffectsHandler::screenLockingChanged, this, [this](bool value) {
            locked = value;
            if (value)
                abort();
        });
        connect(effects, &EffectsHandler::virtualScreenGeometryChanged, this, &Framecut::abort);
        connect(effects, &EffectsHandler::screenRemoved, this, &Framecut::abort);
        connect(effects, &EffectsHandler::activeFullScreenEffectChanged, this, [this] {
            if (!pendingEdit.isEmpty() && !effects->activeFullScreenEffect()) {
                clear();
                QTimer::singleShot(0, this, &Framecut::edit);
            }
        });
        addShortcut("FramecutFullScreen", "Capture Entire Desktop", Command::Desktop, KEY_3, Qt::Key_NumberSign,
                    Qt::Key_F9);
        addShortcut("FramecutRegion", "Capture Region or Window", Command::Region, KEY_4, Qt::Key_Dollar,
                    Qt::Key_F10);
        addShortcut("FramecutControls", "Show Controls or Stop Recording", Command::Controls, KEY_5,
                    Qt::Key_Percent, Qt::Key_F11);
        input()->installInputEventFilter(&filter);
        input()->installInputEventFilter(&restoreKey);
    }
    ~Framecut() override
    {
        if (ui.drawPointer && effects)
            effects->showCursor();
        job.disconnect(this);
        job.closeWriteChannel();
    }
    bool isActive() const override
    {
        return !locked && (ui.selecting || ui.recording || ui.remaining || !ui.status.isEmpty());
    }
    void beforePaint(ScreenPrePaintData &data) override
    {
        displayPass = isDisplayPass(data);
        if (displayPass && ui.selecting) {
#ifdef FRAMECUT_KWIN_6_3
            data.paint = infiniteRegion();
#else
            data.paint = Region::infinite();
#endif
        }
    }
    void afterPaint(const RenderTarget &rt, const RenderViewport &vp, const ScreenRegion &damage,
                    ScreenOutput *out) override
    {
        if (displayPass && isActive() && out && !effects->isScreenLocked())
            ui.draw(rt, vp, out->geometry(), damage, freeze() ? desktop.background(rt, vp, out) : nullptr);
    }
};
KWIN_EFFECT_FACTORY_SUPPORTED(Framecut, "framecut.json", return effects && effects->isOpenGLCompositing();)
#include "framecut.moc"
