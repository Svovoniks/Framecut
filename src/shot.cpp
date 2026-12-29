// SPDX-License-Identifier: GPL-2.0-or-later
#include "shot.h"
#include <QDBusConnection>
#include <QDBusReply>
#include <QDBusUnixFileDescriptor>
#include <QFile>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>

QImage readFrozenFrame(QSize size, QString &error)
{
    QFile frame;
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    if (image.isNull() || !frame.open(STDIN_FILENO, QIODevice::ReadOnly) ||
        frame.size() != image.sizeInBytes() ||
        frame.read(reinterpret_cast<char *>(image.bits()), image.sizeInBytes()) != image.sizeInBytes()) {
        error = "Incomplete frozen frame";
        return {};
    }
    return image;
}

QImage screenshot(QRect region, const QString &window, const QString &outputName, bool cursor, QString &error)
{
    int fd[2];
    if (pipe2(fd, O_CLOEXEC) != 0) {
        error = QString::fromLocal8Bit(strerror(errno));
        return {};
    }
    QFile reader;
    if (!reader.open(fd[0], QIODevice::ReadOnly | QIODevice::Unbuffered, QFileDevice::AutoCloseHandle)) {
        close(fd[0]);
        close(fd[1]);
        error = reader.errorString();
        return {};
    }
    const auto result = [&]() -> QDBusReply<QVariantMap> {
        QDBusUnixFileDescriptor output;
        output.giveFileDescriptor(fd[1]);
        const QString api = "org.kde.KWin.ScreenShot2";
        auto msg = QDBusMessage::createMethodCall(api, "/org/kde/KWin/ScreenShot2", api,
                                                  !outputName.isEmpty() ? "CaptureScreen"
                                                  : window.isEmpty()    ? "CaptureArea"
                                                                        : "CaptureWindow");
        if (!outputName.isEmpty())
            msg << outputName;
        else if (window.isEmpty())
            msg << region.x() << region.y() << uint(region.width()) << uint(region.height());
        else
            msg << window;
        msg << QVariantMap{{"native-resolution", true},
                           {"include-cursor", cursor},
                           {"include-decoration", true},
                           {"include-shadow", false}}
            << QVariant::fromValue(output);
        return QDBusConnection::sessionBus().call(msg, QDBus::Block, 8000);
    }();
    if (!result.isValid()) {
        error = result.error().message();
        return {};
    }
    const auto info = result.value();
    const int w = info["width"].toInt(), h = info["height"].toInt();
    auto format = QImage::Format(info["format"].toInt());
    QImage image(w, h, format);
    if (image.isNull() || info["stride"].toInt() != image.bytesPerLine()) {
        error = "Unexpected image format from KWin";
        return {};
    }
    qsizetype offset = 0;
    while (offset < image.sizeInBytes()) {
        pollfd source{fd[0], POLLIN, 0};
        if (poll(&source, 1, 5000) <= 0) {
            error = "Screen capture timed out";
            return {};
        }
        const ssize_t count = read(fd[0], image.bits() + offset, image.sizeInBytes() - offset);
        if (count <= 0) {
            error = "Truncated screen capture";
            return {};
        }
        offset += count;
    }
    return image;
}
