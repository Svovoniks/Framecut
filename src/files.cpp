// SPDX-License-Identifier: GPL-2.0-or-later
#include "files.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>
#include <fcntl.h>
#include <poll.h>
#include <sys/mman.h>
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

static bool offerWithWayland(QFile &png)
{
    int ready[2];
    if (!png.seek(0) || pipe2(ready, O_CLOEXEC) != 0)
        return false;
    QProcess owner;
    owner.setProgram(QCoreApplication::applicationFilePath());
    owner.setArguments({"offer"});
    owner.setStandardErrorFile(QProcess::nullDevice());
    owner.setChildProcessModifier([input = png.handle(), reply = ready[1]] {
        if (dup2(input, STDIN_FILENO) < 0 || dup2(reply, STDOUT_FILENO) < 0)
            _exit(1);
    });
    const bool started = owner.startDetached();
    close(ready[1]);
    pollfd source{ready[0], POLLIN, 0};
    char ack;
    const bool offered = started && poll(&source, 1, 3000) > 0 && read(ready[0], &ack, 1) == 1 && ack == '1';
    close(ready[0]);
    return offered;
}

bool copyPng(const QString &path, const QImage &image, bool *editable)
{
    if (editable)
        *editable = false;
    QFile png(path);
    if (!path.isEmpty()) {
        if (!png.open(QIODevice::ReadOnly))
            return false;
    } else {
        // The selector can reuse the anonymous frame buffer for the editable
        // PNG. Rewind and truncate so there are no trailing raw image bytes.
        // QProcess sets up its own stdin before running the child modifier.
        const int fd =
            editable ? fcntl(STDIN_FILENO, F_DUPFD_CLOEXEC, 3) : memfd_create("framecut", MFD_CLOEXEC);
        if (fd < 0 || !png.open(fd, QIODevice::ReadWrite, QFileDevice::AutoCloseHandle)) {
            if (fd >= 0)
                close(fd);
            qWarning() << "Unable to open clipboard buffer" << strerror(errno);
            return false;
        }
        if (!png.resize(0) || !png.seek(0) || !image.save(&png, "PNG") || !png.seek(0)) {
            qWarning() << "Unable to prepare clipboard PNG" << png.errorString();
            return false;
        }
        if (editable)
            *editable = true;
    }
    if (offerWithWayland(png))
        return true;
    // Older compositors may only support wl-copy's legacy protocols.
    if (!png.seek(0))
        return false;
    QString exe = QStandardPaths::findExecutable("wl-copy");
    if (exe.isEmpty())
        exe = QDir::homePath() + "/.local/lib/area-shot/wl-copy";
    QProcess copy;
    copy.setChildProcessModifier([fd = png.handle()] {
        if (dup2(fd, STDIN_FILENO) < 0)
            _exit(1);
    });
    copy.setStandardOutputFile(QProcess::nullDevice());
    copy.start(exe, {"--type", "image/png"});
    if (copy.waitForFinished(4000) && copy.exitStatus() == QProcess::NormalExit && copy.exitCode() == 0)
        return true;
    const QString reason = copy.error() == QProcess::UnknownError ? QString("exit code %1").arg(copy.exitCode())
                                                                  : copy.errorString();
    if (copy.state() != QProcess::NotRunning) {
        copy.kill();
        copy.waitForFinished();
    }
    qWarning() << "wl-copy failed" << reason << copy.readAllStandardError().right(300);
    return false;
}
