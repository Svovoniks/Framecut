// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QElapsedTimer>
#include <QPainter>

// The effect and its local helper share a pipe. Only presses inside the
// recording are sent, in the current logical coordinates of the capture.
struct ClickPosition {
    qint32 x, y, width, height;
};

class ClickRing
{
    QPoint center;
    QElapsedTimer age;
    static constexpr int duration = 480;

  public:
    static constexpr int maxActive = 12;
    explicit ClickRing(QPoint point) : center(point) { age.start(); }
    QRect bounds() const { return QRect(center - QPoint(26, 26), QSize(53, 53)); }
    bool expired() const { return age.elapsed() >= duration; }

    void paint(QPainter &p) const
    {
        const qreal t = qMin(1., age.elapsed() / qreal(duration));
        const qreal radius = 22 - 9 * (1 - t) * (1 - t) * (1 - t);
        p.save();
        p.setRenderHint(QPainter::Antialiasing);
        p.setOpacity(qMin(1., (1 - t) * 1.6));
        p.setBrush(Qt::NoBrush);
        // Keep the center clear. The thin light rim reads on dark backgrounds.
        p.setPen(QPen(QColor(255, 255, 255, 215), 4.5));
        p.drawEllipse(QPointF(center), radius, radius);
        p.setPen(QPen(QColor(18, 18, 20, 214), 2.5));
        p.drawEllipse(QPointF(center), radius, radius);
        p.restore();
    }
};
