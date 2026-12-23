// SPDX-License-Identifier: GPL-2.0-or-later
#include "files.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>
#include <unistd.h>

QString destination(bool video, bool edited)
{
    const auto target = qgetenv("FRAMECUT_SAVE_TO");
    auto location = video ? QStandardPaths::MoviesLocation : QStandardPaths::PicturesLocation;
    if (target == "desktop")
        location = QStandardPaths::DesktopLocation;
    else if (target == "documents")
        location = QStandardPaths::DocumentsLocation;
    else if (target == "downloads")
        location = QStandardPaths::DownloadLocation;
    const auto folder = QStandardPaths::writableLocation(location);
    if (folder.isEmpty())
        return {};
    QDir dir(folder);
    if (location == QStandardPaths::MoviesLocation || location == QStandardPaths::PicturesLocation)
        dir.setPath(dir.filePath(video ? "Recordings" : "Screenshots"));
    if (!dir.mkpath("."))
        return {};
    return dir.filePath(QString("%1_%2_%3.%4")
                            .arg(video    ? "Recording"
                                 : edited ? "Annotated"
                                          : "Screenshot",
                                 QDateTime::currentDateTime().toString("yyyy-MM-dd_HH-mm-ss-zzz"),
                                 QUuid::createUuid().toString(QUuid::Id128).left(5), video ? "mp4" : "png"));
}
bool savePng(const QImage &image, const QString &path)
{
    QSaveFile file(path);
    return !path.isEmpty() && file.open(QIODevice::WriteOnly) && image.save(&file, "PNG") && file.commit();
}
bool copyPng(const QString &path, const QImage &image, bool keepForEdit)
{
    QString exe = QStandardPaths::findExecutable("wl-copy");
    if (exe.isEmpty())
        exe = QDir::homePath() + "/.local/lib/area-shot/wl-copy";
    QProcess copy;
    if (keepForEdit) {
        // The effect supplied a seekable, anonymous file on stdin. Encode once
        // and let wl-copy read those same bytes, leaving the PNG available to edit.
        QFile png;
        if (!png.open(STDIN_FILENO, QIODevice::ReadWrite) || !image.save(&png, "PNG") || !png.seek(0))
            return false;
        copy.setInputChannelMode(QProcess::ForwardedInputChannel);
    } else if (!path.isEmpty())
        copy.setStandardInputFile(path);
    copy.setStandardOutputFile(QProcess::nullDevice());
    copy.setStandardErrorFile(QProcess::nullDevice());
    copy.start(exe, {"--type", "image/png"});
    if (path.isEmpty() && !keepForEdit) {
        // Stream the PNG directly to wl-copy without creating even a temporary screenshot.
        if (!image.save(&copy, "PNG"))
            return false;
        copy.closeWriteChannel();
    }
    return copy.waitForFinished(4000) && copy.exitStatus() == QProcess::NormalExit && copy.exitCode() == 0;
}
