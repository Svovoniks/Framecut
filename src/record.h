// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QImage>
#include <QRect>
#include <QString>
#include <QUuid>
int record(const QRect &rect, const QString &audio, const QString &path, const QString &outputName,
           const QUuid &windowId, bool cursor, QImage &preview);
