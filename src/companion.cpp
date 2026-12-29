// SPDX-License-Identifier: GPL-2.0-or-later
#include "files.h"
#include "record.h"
#include "shot.h"
#include <QApplication>
#include <QBuffer>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDebug>
#include <sys/stat.h>

int main(int argc, char **argv)
{
    umask(0077);
    if (argc == 2 && QByteArray(argv[1]) == "offer")
        return offerClipboard();
    if (argc == 3 && QByteArray(argv[1]) == "edit") {
        QApplication app(argc, argv);
        app.setDesktopFileName("org.framecut.Capture");
        const auto target = app.arguments()[2];
        return editShot(target == "--clipboard-only" ? QString() : target);
    }
    // KPipeWire 6.6 queries the Qt platform while negotiating video formats.
    QGuiApplication app(argc, argv);
    auto a = app.arguments();
    const bool window = a.removeAll("--window");
    const bool copy = !a.removeAll("--no-copy");
    const bool clipboardOnly = a.removeAll("--clipboard-only");
    const bool keepForEdit = a.removeAll("--keep-for-edit");
    const bool showCursor = a.removeAll("--show-cursor");
    const bool hideCursor = a.removeAll("--hide-cursor");
    const bool frozen = a.value(1) == "frozen";
    const bool video = a.value(1) == "record";
    if (frozen ? a.size() != 4 : ((a.size() != 7 && a.size() != 8) || (!video && a[1] != "shot")))
        return 2;
    const QRect rect = frozen ? QRect(0, 0, a[2].toInt(), a[3].toInt())
                              : QRect(a[2].toInt(), a[3].toInt(), a[4].toInt(), a[5].toInt());
    if (rect.width() < 2 || rect.height() < 2)
        return 2;
    const QUuid windowId = window ? QUuid(a.value(7)) : QUuid();
    if ((window && (!video || windowId.isNull())) || (clipboardOnly && (video || !copy)) ||
        (keepForEdit && !clipboardOnly))
        return 2;
    const QString path = clipboardOnly ? QString() : destination(video);
    if (!clipboardOnly && path.isEmpty()) {
        qWarning() << "Could not create the capture directory";
        return 1;
    }
    QJsonObject reply{{"path", path}};
    QImage image;
    if (video) {
        if (!QStringList{"mic", "system", "off"}.contains(a[6]))
            return 2;
        const auto temp = path.chopped(4) + ".part.mp4";
        const QString output = window ? QString() : a.value(7);
        if (record(rect, a[6], temp, output, windowId, !hideCursor, image) != 0 || !QFile::rename(temp, path)) {
            if (!QFileInfo(temp).size())
                QFile::remove(temp);
            return 1;
        }
    } else {
        QString error;
        image = frozen ? readFrozenFrame(rect.size(), error)
                       : screenshot(rect, a[6] == "-" ? QString() : a[6], a.value(7), showCursor, error);
        if (image.isNull() || (!clipboardOnly && !savePng(image, path))) {
            qWarning() << "Unable to capture screenshot" << error;
            return 1;
        }
        if (copy) {
            bool editable = false;
            const bool copied = copyPng(path, image, keepForEdit ? &editable : nullptr);
            if (!copied && clipboardOnly) {
                qWarning() << "Unable to copy screenshot to clipboard";
                if (!editable)
                    return 1;
            }
            reply["copied"] = copied;
            reply["editable"] = editable;
        }
    }
    if (!image.isNull()) {
        QBuffer buffer;
        buffer.open(QIODevice::WriteOnly);
        image.scaled(440, 256, Qt::KeepAspectRatio, Qt::SmoothTransformation).save(&buffer, "PNG");
        reply["preview"] = QString::fromLatin1(buffer.data().toBase64());
    }
    puts(QJsonDocument(reply).toJson(QJsonDocument::Compact).constData());
    return 0;
}
