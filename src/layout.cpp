// SPDX-License-Identifier: GPL-2.0-or-later
#include "overlay.h"

// One layout for paint, hover, press and release. A mode change must never
// move a different control under the finger or change the toolbar width.
QRect Overlay::control(int id) const
{
    const bool small = compact();
    const int naturalWidth = small ? 400 : 536;
    const int width = qMin(naturalWidth, qMax(1, host.width() - 16));
    const int margin = qBound(8, host.height() / 20, 34);
    const int y = top ? host.y() + margin : host.y() + host.height() - margin - 54;
    const int x = host.x() + (host.width() - width) / 2;
    auto box = [&](int left, int w) {
        auto at = [&](int i) { return x + qRound(double(i * width) / naturalWidth); };
        return QRect(at(left), y + 7, at(left + w) - at(left), 40);
    };
    switch (id) {
    case Close:
        return box(4, 36);
    case Options:
        return small ? box(270, 77) : box(315, 112);
    case Run:
        return small ? box(351, 44) : box(437, 93);
    case Background:
        return {x, y, width, 54};
    default:
        if (id < ScreenShot || id >= ModeCount)
            return {};
        const int slot = modeSlot(Mode(id));
        if (small)
            return box(44 + slot * 36 + (id >= RecordDisplay ? 6 : 0), 35);
        return box(49 + slot * 41 + (id >= RecordDisplay ? 13 : 0), 39);
    }
}

void Overlay::openMenu(Control id)
{
    menu = id;
    menuFocus = -1;
    scroll = maxScroll = 0;
    popup = {};
    items.clear();
    menuTile = {};
    if (menu == None)
        return;

    int y = 8;
    auto add = [&](Control item, QString label, QString heading = {}) {
        if (!heading.isEmpty())
            y += items.isEmpty() ? 23 : 34;
        items.append({item, label, heading, y});
        y += 26;
    };
    auto toggle = [&](Control item, QString heading = {}) {
        add(item, options[item - CopyShots].label, heading);
    };
    if (menu == OptionsMenu) {
        add(SaveDefault, video() ? "Recordings" : "Screenshots", "Save to");
        add(SaveDesktop, "Desktop");
        add(SaveDocuments, "Documents");
        add(SaveDownloads, "Downloads");
        if (!video())
            add(SaveClipboard, "Clipboard Only");
        add(TimerOff, "None", "Timer");
        add(Timer5, "5 Seconds");
        add(Timer10, "10 Seconds");
        toggle(ShowThumbnail, "Options");
        toggle(RememberSelection);
    }
    if (video()) {
        add(AudioOff, "None", "Audio Input");
        add(Microphone, "Microphone");
        add(SystemAudio, "System Audio");
    }
    if (menu == OptionsMenu) {
        toggle(video() ? VideoCursor : ShotCursor, "Capture");
        if (video()) {
            toggle(ShowClicks);
            toggle(RememberAudio);
        } else if (!clipboardOnly)
            toggle(CopyShots);
    }
    const QRect bar = control(Background);
    const int available = (top ? host.bottom() - bar.bottom() : bar.top() - host.top()) - 14;
    const int h = qMin(y + 8, available);
    const int w = qMin(menu == AudioMenu ? 192 : 238, host.width() - 16);
    const int x = qBound(host.left() + 8, control(Options).x() - 6, host.right() - w - 7);
    popup = {x, top ? bar.bottom() + 7 : bar.top() - h - 6, w, h};
    maxScroll = y + 8 - h;
    if (menu == AudioMenu)
        focusItem(audio);
}

QRect Overlay::row(const MenuItem &item) const
{
    return {popup.left() + 5, popup.top() + item.y - scroll, popup.width() - 10, 26};
}

void Overlay::focusItem(int index)
{
    menuFocus = index;
    const auto &item = items.at(index);
    const int bottom = item.y + 26 + 8 - popup.height();
    scroll = qBound(qMax(0, bottom), scroll, item.y - (item.heading.isEmpty() ? 8 : 31));
}

int Overlay::itemAt(int id) const
{
    for (int i = 0; i < items.size(); ++i)
        if (items.at(i).id == id)
            return i;
    return -1;
}

bool Overlay::checked(Control id) const
{
    if (id >= SaveDefault && id <= SaveClipboard)
        return clipboardShot() ? id == SaveClipboard : saveTo == id - SaveDefault;
    if (id >= TimerOff && id <= Timer10)
        return delay == 5 * (id - TimerOff);
    if (id >= AudioOff && id <= SystemAudio)
        return audio == id - AudioOff;
    return enabled(id);
}

int Overlay::hit(QPoint pt) const
{
    if (!panel || dragging)
        return None;
    if (menu != None && popup.contains(pt)) {
        if (popup.adjusted(0, 5, 0, -5).contains(pt))
            for (const auto &item : items)
                if (row(item).contains(pt))
                    return item.id;
        return menu;
    }
    for (int id = ScreenShot; id <= Background; ++id)
        if (control(id).contains(pt))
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
    if (badgeMoved)
        return Qt::ClosedHandCursor;
    if (!selecting || !region() || menu != None || hit(pointer) != None || pressed != None)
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
    const auto box = QRect(host.right() - 160, host.top() + 22, 138, 44).translated(badgeOffset);
    return box.intersects(badgeExclusion) ? QRect() : box;
}
void Overlay::placeBadgeOutside(const QRect &capture, const QList<QRect> &screens)
{
    const QRect initial = badge();
    // Include the shadow. An empty badge has neither a drawing nor a hit target.
    badgeExclusion = capture.adjusted(-22, -22, 22, 22);
    if (!badge().isEmpty())
        return;
    for (const QRect &screen : screens) {
        const QRect inset = screen.adjusted(22, 22, -22, -22);
        for (int y : {inset.top(), inset.bottom() - initial.height() + 1}) {
            for (int x : {inset.right() - initial.width() + 1, inset.left()}) {
                const QRect candidate(QPoint(x, y), initial.size());
                if (screen.contains(candidate) && !candidate.intersects(badgeExclusion)) {
                    badgeOffset += candidate.topLeft() - initial.topLeft();
                    return;
                }
            }
        }
    }
}
void Overlay::moveBadge(QPoint topLeft, const QRect &screen)
{
    const auto r = badge();
    topLeft.setX(qBound(screen.left(), topLeft.x(), screen.right() - r.width() + 1));
    topLeft.setY(qBound(screen.top(), topLeft.y(), screen.bottom() - r.height() + 1));
    if (!badgeExclusion.intersects(QRect(topLeft, r.size())))
        badgeOffset += topLeft - r.topLeft();
}
QRect Overlay::card() const
{
    const QSize size = videoNotice        ? QSize(272, preview.isNull() ? 54 : 196)
                       : preview.isNull() ? QSize(qMin(324, host.width() - 48), 54)
                                          : QSize(244, 180);
    return QRect(host.bottomRight() - QPoint(size.width() + 23, size.height() + 27), size);
}
QRect Overlay::cardAction() const
{
    const auto r = card();
    const int w = videoNotice ? 120 : 54;
    const int y = preview.isNull() ? r.center().y() : r.bottom() - 20;
    return {r.right() - w - 10, y - 14, w, 28};
}
QRect Overlay::passiveBounds() const
{
    return (recording || remaining) ? badge() : status.isEmpty() ? QRect() : card();
}
QRectF Overlay::cursorBox() const
{
    if (shape() == Qt::CrossCursor)
        return {pointer - QPoint(18, 18), QSize(37, 37)};
    if (sprite.isNull())
        return {pointer - QPoint(2, 2), QSize(24, 28)};
    return {QPointF(pointer) - hotspot, sprite.deviceIndependentSize()};
}
