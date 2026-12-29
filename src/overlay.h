// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "clicks.h"
#include "painttypes.h"
#include <QImage>
#include <QList>
#include <QPoint>
#include <QRect>
#include <algorithm>
#include <array>

namespace KWin
{
class GLTexture;
class RenderTarget;
class RenderViewport;
} // namespace KWin

// Mode numbers are persisted. Keep RecordRegion at 4 even though its button moves.
enum Mode { ScreenShot, WindowShot, RegionShot, RecordDisplay, RecordRegion, RecordWindow, ModeCount };
inline constexpr std::array modeOrder{ScreenShot,    WindowShot,   RegionShot,
                                      RecordDisplay, RecordWindow, RecordRegion};
constexpr int modeSlot(Mode mode)
{
    return std::find(modeOrder.begin(), modeOrder.end(), mode) - modeOrder.begin();
}
enum Control {
    None = -1,
    Close = ModeCount,
    Options,
    Run,
    Background,
    SaveDefault,
    SaveDesktop,
    SaveDocuments,
    SaveDownloads,
    SaveClipboard,
    TimerOff,
    Timer5,
    Timer10,
    AudioOff,
    Microphone,
    SystemAudio,
    AudioMenu,
    CopyShots,
    ShotCursor,
    VideoCursor,
    ShowClicks,
    RememberAudio,
    ShowThumbnail,
    RememberSelection,
    OptionsMenu
};

struct Overlay {
    Mode mode = RegionShot;
    bool selecting = false, panel = false, recording = false, finishing = false;
    bool top = false, dragging = false, moving = false, drawPointer = false;
    bool badgeHeld = false, badgeMoved = false, videoNotice = false;
    QPoint badgeOffset;
    QRect badgeExclusion;
    QRect clickArea;
    QList<ClickRing> clicks;
    Control menu = None;
    struct Option {
        QString key, label;
        bool enabled;
    };
    Option options[OptionsMenu - CopyShots] = {
        {"CopyShots", "Copy to Clipboard", true},
        {"ShotCursor", "Show Mouse Pointer", false},
        {"VideoCursor", "Show Mouse Pointer", true},
        {"ShowClicks", "Show Mouse Clicks", false},
        {"RememberAudio", "Remember Audio Source", false},
        {"ShowThumbnail", "Show Floating Thumbnail", true},
        {"RememberSelection", "Remember Last Selection", true},
    };
    bool enabled(Control option) const { return options[option - CopyShots].enabled; }
    struct MenuItem {
        Control id;
        QString label, heading;
        int y;
    };
    QList<MenuItem> items;
    QRect popup;
    bool clipboardOnly = false;
    int scroll = 0, maxScroll = 0, saveTo = 0, delay = 0, remaining = 0;
    void openMenu(Control id);
    void focusItem(int index);
    int itemAt(int id) const;
    bool checked(Control id) const;
    QRect row(const MenuItem &item) const;
    Qt::Edges resizing;
    QRect host, selection;
    QPoint pointer;
    int audio = 0, menuFocus = -1, pressed = None, tooltip = None;
    QString status;
    QImage preview, sprite;
    QPointF hotspot;
    int seconds = -1;

    bool video() const { return mode >= RecordDisplay; }
    bool clipboardShot() const { return !video() && clipboardOnly; }
    bool window() const { return mode == WindowShot || mode == RecordWindow; }
    bool region() const { return mode == RegionShot || mode == RecordRegion; }
    bool valid() const { return selection.width() >= 2 && selection.height() >= 2; }
    bool compact() const { return host.width() < 552; }
    QRect control(int id) const;
    int hit(QPoint pt) const;
    void positionPanel();
    Qt::Edges edges(QPoint pt) const;
    Qt::CursorShape shape() const;
    QRect badge() const;
    void placeBadgeOutside(const QRect &capture, const QList<QRect> &screens);
    void moveBadge(QPoint topLeft, const QRect &screen);
    QRect card() const;
    QRect cardAction() const;
    QRect passiveBounds() const;
    QRectF cursorBox() const;
    void draw(const KWin::RenderTarget &rt, const KWin::RenderViewport &vp, const QRect &screen,
              const ScreenRegion &damage, KWin::GLTexture *background) const;

    // CPU-side cache only. No GL resources survive a change of compositor context.
    struct Tile {
        QImage pixels;
        QString key;
        QRect box;
        qreal scale = 0;
    };
    mutable Tile toolbar, menuTile, message, marker;
};
