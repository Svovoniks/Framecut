// SPDX-License-Identifier: GPL-2.0-or-later
#include <QSvgRenderer>
#include <QPainter>
#include <QImage>
#include <QDebug>
#include <QCoreApplication>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if (argc != 2)
        return 1;
    QSvgRenderer render(QString::fromLocal8Bit(argv[1]));
    if (!render.isValid())
        return 1;
    for (int n : {16, 22, 24, 32, 36, 48, 64, 96, 128, 256, 512, 1024}) {
        QImage im(n, n, QImage::Format_ARGB32_Premultiplied);
        im.fill(Qt::transparent);
        QPainter p(&im);
        render.render(&p);
        p.end();
        int lavender = 0, highlight = 0;
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j) {
                auto px = im.pixelColor(i, j);
                if (px.alpha() < 200)
                    continue;
                lavender += px.blue() > 225 && px.blue() - px.red() > 30 && px.red() > 120 && px.green() > 100;
                if (i > n * .74 && i < n * .88 && j > n * .32 && j < n * .47)
                    highlight = qMax(highlight, qMin(px.red(), px.green()));
            }
        qInfo() << n << "px    lavender pixels" << lavender << "peak glint" << highlight;
        if (lavender < n * n * .42 || highlight < 200)
            return 2;
        const auto rear = im.pixelColor(n / 3, n / 5);
        const auto front = im.pixelColor(n / 2, n * 4 / 5);
        if (rear.alpha() < 200 || front.alpha() < 200 || front.red() - rear.red() < 12)
            return 4;
        for (int x : {0, n - 1})
            for (int y : {0, n - 1})
                if (im.pixelColor(x, y).alpha() != 0)
                    return 3;
    }
    return 0;
}
