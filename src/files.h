// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QImage>
#include <QString>

QString destination(bool video, bool edited = false);
bool savePng(const QImage &image, const QString &path);
bool copyPng(const QString &path, const QImage &image = {}, bool *editable = nullptr);
int offerClipboard();
int editShot(const QString &path);
