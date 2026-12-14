// SPDX-License-Identifier: GPL-2.0-or-later
#include "overlay.h"

// One layout for paint, hover, press and release. A mode change must never
// move a different control under the finger or change the toolbar width.
QRect Overlay::control(int id) const
{
    const bool small = compact();
    const int naturalWidth = small ? 414 : 570;
    const int width = qMin(naturalWidth, qMax(1, host.width() - 16));
    const int margin = qBound(8, host.height() / 20, 34);
    const int y = top ? host.y() + margin : host.y() + host.height() - margin - 64;
    const int x = host.x() + (host.width() - width) / 2;
    const int pitch = small ? 42 : 48;
    auto box = [&](int left, int dy, int w, int h) {
        auto at = [&](int i) { return x + qRound(double(i * width) / naturalWidth); };
        return QRect(at(left), y + dy, at(left + w) - at(left), h);
    };
    switch (id) {
    case Close:
        return box(8, 12, 38, 40);
    case Sound:
        return small ? box(299, 10, 48, 44) : box(342, 10, 102, 44);
    case Run:
        return small ? box(354, 10, 50, 44) : box(452, 10, 108, 44);
    case Background:
        return box(0, 0, naturalWidth, 64);
    case AudioMenu:
    case AudioOff:
    case Microphone:
    case SystemAudio: {
        const int w = qMin(198, qMax(1, host.width() - 16));
        const int left = qBound(host.left() + 8, control(Sound).center().x() - w / 2, host.right() - w - 7);
        const int base = top ? y + 74 : y - 132;
        if (id == AudioMenu)
            return {left, base, w, 122};
        return {left + 6, base + 7 + (id - AudioOff) * 36, w - 12, 36};
    }
    default:
        if (id < ScreenShot || id > RecordRegion)
            return {};
        return box((small ? 53 : 64) + id * pitch + (id >= RecordDisplay ? (small ? 17 : 20) : 0), 9, pitch - 2,
                   46);
    }
}

int Overlay::hit(QPoint pt) const
{
    if (!panel || dragging)
        return None;
    if (menu)
        for (int id = AudioOff; id <= AudioMenu; ++id)
            if (control(id).contains(pt))
                return id;
    for (int id = ScreenShot; id <= Background; ++id)
        if ((id != Sound || video()) && control(id).contains(pt))
            return id;
    return None;
}

void Overlay::positionPanel()
{
    // Pick a side once, and only reconsider it at the end of a drag.
    // Never chase a pointer that is moving toward a control.
    top = false;
    const QRect bottom = control(Background).adjusted(-10, -10, 10, 10);
    if (!bottom.contains(pointer) && !bottom.intersects(selection))
        return;
    top = true;
    const QRect upper = control(Background).adjusted(-10, -10, 10, 10);
    if (upper.contains(pointer) || (upper.intersects(selection) && !bottom.contains(pointer)))
        top = false;
}

Qt::Edges Overlay::edges(QPoint pt) const
{
    if (!panel || !region() || !valid() || !selection.adjusted(-8, -8, 8, 8).contains(pt))
        return {};
    Qt::Edges e;
    const int dx = pt.x() - selection.x(), dy = pt.y() - selection.y();
    if (qAbs(dx) <= 8 && dx <= selection.width() / 2)
        e |= Qt::LeftEdge;
    else if (qAbs(dx - selection.width()) <= 8)
        e |= Qt::RightEdge;
    if (qAbs(dy) <= 8 && dy <= selection.height() / 2)
        e |= Qt::TopEdge;
    else if (qAbs(dy - selection.height()) <= 8)
        e |= Qt::BottomEdge;
    return e;
}

Qt::CursorShape Overlay::shape() const
{
    if (!selecting || !region() || menu || hit(pointer) != None || pressed != None)
        return Qt::ArrowCursor;
    const Qt::Edges e = dragging ? resizing : edges(pointer);
    if (e & (Qt::LeftEdge | Qt::RightEdge)) {
        if (e & (Qt::TopEdge | Qt::BottomEdge))
            return e.testFlag(Qt::LeftEdge) == e.testFlag(Qt::TopEdge) ? Qt::SizeFDiagCursor
                                                                       : Qt::SizeBDiagCursor;
        return Qt::SizeHorCursor;
    }
    if (e)
        return Qt::SizeVerCursor;
    if (moving)
        return Qt::ClosedHandCursor;
    if (!dragging && panel && selection.contains(pointer))
        return Qt::OpenHandCursor;
    return Qt::CrossCursor;
}

QRect Overlay::badge() const
{
    return {host.right() - 146, host.top() + 22, 124, 44};
}
QRect Overlay::card() const
{
    const QSize size = preview.isNull() ? QSize(qMin(324, host.width() - 48), 54) : QSize(244, 180);
    return QRect(host.bottomRight() - QPoint(size.width() + 23, size.height() + 27), size);
}
QRect Overlay::passiveBounds() const
{
    return recording ? badge() : status.isEmpty() ? QRect() : card();
}
QRectF Overlay::cursorBox() const
{
    if (shape() == Qt::CrossCursor)
        return {pointer - QPoint(18, 18), QSize(37, 37)};
    if (sprite.isNull())
        return {pointer - QPoint(2, 2), QSize(24, 28)};
    return {QPointF(pointer) - hotspot, sprite.deviceIndependentSize()};
}
