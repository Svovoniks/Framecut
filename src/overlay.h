// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QImage>
#include <QPoint>
#include <QRect>

namespace KWin
{
class RenderViewport;
}

enum Mode { ScreenShot, WindowShot, RegionShot, RecordDisplay, RecordRegion };
enum Control { None = -1, Close = 5, Sound, Run, Background, AudioOff, Microphone, SystemAudio, AudioMenu };

struct Overlay {
    Mode mode = RegionShot;
    bool selecting = false, panel = false, recording = false, finishing = false;
    bool top = false, dragging = false, moving = false, drawPointer = false, menu = false;
    Qt::Edges resizing;
    QRect host, selection;
    QPoint pointer;
    int audio = 0, menuFocus = 0, pressed = None, tooltip = None;
    QString status;
    QImage preview, sprite;
    QPointF hotspot;
    int seconds = -1;

    bool video() const { return mode >= RecordDisplay; }
    bool region() const { return mode == RegionShot || mode == RecordRegion; }
    bool valid() const { return selection.width() >= 2 && selection.height() >= 2; }
    bool compact() const { return host.width() < 602; }
    QRect control(int id) const;
    int hit(QPoint pt) const;
    void positionPanel();
    Qt::Edges edges(QPoint pt) const;
    Qt::CursorShape shape() const;
    QRect badge() const;
    QRect card() const;
    QRect passiveBounds() const;
    QRectF cursorBox() const;
    void draw(const KWin::RenderViewport &vp, const QRect &screen) const;

    // CPU-side cache only. No GL resources survive a change of compositor context.
    struct Tile {
        QImage pixels;
        QString key;
        QRect box;
        qreal scale = 0;
    };
    mutable Tile toolbar, message, marker;
};
