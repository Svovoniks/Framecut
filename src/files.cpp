// SPDX-License-Identifier: GPL-2.0-or-later
#include "files.h"
#include <QDateTime>
#include <QDir>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

QString destination(bool video, bool edited)
{
    const auto folder = QStandardPaths::writableLocation(video ? QStandardPaths::MoviesLocation
                                                               : QStandardPaths::PicturesLocation);
    if (folder.isEmpty())
        return {};
    QDir dir(folder + (video ? "/Recordings" : "/Screenshots"));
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
bool copyPng(const QString &path)
{
    QString exe = QStandardPaths::findExecutable("wl-copy");
    if (exe.isEmpty())
        exe = QDir::homePath() + "/.local/lib/area-shot/wl-copy";
    QProcess copy;
    copy.setStandardInputFile(path);
    copy.setStandardOutputFile(QProcess::nullDevice());
    copy.setStandardErrorFile(QProcess::nullDevice());
    copy.start(exe, {"--type", "image/png"});
    return copy.waitForFinished(4000) && copy.exitStatus() == QProcess::NormalExit && copy.exitCode() == 0;
}
