// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QImage>
#include <QString>
QImage readFrozenFrame(QSize size, QString &error);
QImage screenshot(QRect region, const QString &window, const QString &outputName, bool cursor, QString &error);
