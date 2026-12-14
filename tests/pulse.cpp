// SPDX-License-Identifier: GPL-2.0-or-later
#include <QApplication>
#include <QTimer>
#include <QPainter>
#include <QWidget>
#include <QElapsedTimer>
#include <cmath>
class Pulse : public QWidget
{
    int frame = 0;
    // The demo uses a real animated Qt client as a high-contrast subject. Its
    // elapsed time comes from the test window, independent of the compositor.
    QElapsedTimer clock;
    bool stopwatch = QCoreApplication::arguments().contains("--clock");
    void paintStopwatch(QPainter &p)
    {
        const double seconds = clock.elapsed() / 1000.;
        QRadialGradient background(rect().center(), width() * .63);
        background.setColorAt(0, QColor("#213047"));
        background.setColorAt(1, QColor("#0c1323"));
        p.fillRect(rect(), background);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(width() / 2., height() / 2.);
        p.save();
        for (int i = 0; i < 120; ++i) {
            const bool longTick = i % 10 == 0;
            p.setPen(QPen(QColor(193, 219, 251, longTick ? 165 : 65), longTick ? 2 : 1, Qt::SolidLine,
                          Qt::RoundCap));
            p.drawLine(0, -143, 0, longTick ? -133 : -138);
            p.rotate(3);
        }
        p.restore();
        const qreal angle = fmod(seconds * 36., 360.);
        p.setPen(QPen(QColor("#34455f"), 5));
        p.drawEllipse(QPointF(), 120, 120);
        p.setPen(QPen(QColor("#67dfc4"), 5, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(QRectF(-120, -120, 240, 240), 90 * 16, -qRound(angle * 16));
        p.save();
        p.rotate(angle);
        p.setBrush(QColor("#eafef6"));
        p.setPen(QPen(QColor("#44bfac"), 3));
        p.drawEllipse(QPointF(0, -120), 6, 6);
        p.restore();
        QFont f("Noto Sans");
        f.setWeight(QFont::Medium);
        f.setPixelSize(43);
        p.setFont(f);
        p.setPen(QColor("#f7f8ff"));
        p.drawText(QRectF(-116, -40, 232, 64), Qt::AlignCenter,
                   QString("%1:%2.%3")
                       .arg(int(seconds) / 60, 2, 10, QChar('0'))
                       .arg(int(seconds) % 60, 2, 10, QChar('0'))
                       .arg(int(seconds * 10) % 10));
        f.setPixelSize(14);
        p.setFont(f);
        p.setPen(QColor("#a8bed6"));
        p.drawText(QRectF(-92, 24, 184, 22), Qt::AlignCenter, "Elapsed time");
    }

  public:
    Pulse()
    {
        resize(560, 360);
        clock.start();
        setWindowTitle(stopwatch ? "Stopwatch" : "Running clock");
        auto t = new QTimer(this);
        connect(t, &QTimer::timeout, this, [this] {
            ++frame;
            update();
        });
        t->start(50);
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        if (stopwatch)
            return paintStopwatch(p);
        p.fillRect(rect(), QColor("#1e4576"));
        p.fillRect((frame * 10) % width(), 0, 28, height(), QColor("#ff8e66"));
        p.setPen(Qt::white);
        p.setFont(QFont("Sans Serif", 36));
        p.drawText(rect(), Qt::AlignCenter, QString("Frame %1").arg(frame));
    }
};
int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    Pulse w;
    w.show();
    return app.exec();
}
