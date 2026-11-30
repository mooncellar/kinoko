// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#include "fileops.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStorageInfo>
#include <QTemporaryFile>

#include <KFormat>
#include <KLocalizedString>

#include <cerrno>
#include <cstdio> // renameat2
#include <cstring>
#include <fcntl.h> // AT_FDCWD, posix_fadvise
#include <linux/fs.h> // FICLONE
#include <sys/ioctl.h>
#include <unistd.h> // fsync

using namespace Qt::Literals::StringLiterals;

namespace
{
constexpr qint64 chunkSize = 8 * 1024 * 1024; // copy 8 MiB at a time

// Returns 0 or an errno value.
int renameNoReplace(const QString &from, const QString &to)
{
    const QByteArray fromBytes = QFile::encodeName(from);
    const QByteArray toBytes = QFile::encodeName(to);

    // RENAME_NOREPLACE makes the kernel refuse if "to" exists. No race
    // between checking and renaming.
    if (::renameat2(AT_FDCWD, fromBytes.constData(), AT_FDCWD, toBytes.constData(), RENAME_NOREPLACE) == 0) {
        return 0;
    }
    const int error = errno;

    // Some file systems (e.g. certain network shares) don't support it.
    if (error == EINVAL || error == ENOSYS) {
        if (QFileInfo::exists(to) || QFileInfo(to).isSymLink()) {
            return EEXIST;
        }
        return ::rename(fromBytes.constData(), toBytes.constData()) == 0 ? 0 : errno;
    }
    return error;
}

QString errorMessage(int error, const QString &from, const QString &to)
{
    switch (error) {
    case EEXIST:
        return i18n("“%1” already exists.", to);
    case ENOENT:
        return i18n("“%1” no longer exists.", from);
    case EACCES:
    case EPERM:
        return i18n("No permission to move “%1”.", QFileInfo(from).fileName());
    default:
        return i18n("Could not move “%1”: %2", QFileInfo(from).fileName(), QString::fromLocal8Bit(std::strerror(error)));
    }
}

QByteArray checksumFromDisk(const QString &path, const std::atomic_bool *cancel)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    // Drop the page cache so we verify what's actually on disk.
    ::posix_fadvise(file.handle(), 0, 0, POSIX_FADV_DONTNEED);

    QCryptographicHash hash(QCryptographicHash::Sha256);
    while (!file.atEnd()) {
        if (cancel && cancel->load()) {
            return {};
        }
        hash.addData(file.read(chunkSize));
    }
    return hash.result();
}
}

QString FileOps::moveFile(const QString &from, const QString &to)
{
    const int error = renameNoReplace(from, to);
    if (error == 0) {
        return {};
    }
    if (error == EXDEV) {
        return i18n("“%1” is on another drive.", QFileInfo(from).fileName());
    }
    return errorMessage(error, from, to);
}

QString FileOps::copyVerified(const QString &from, const QString &to, const std::atomic_bool *cancel, const ProgressCallback &progress)
{
    const QFileInfo fromInfo(from);
    const QString fileName = fromInfo.fileName();
    if (QFileInfo::exists(to) || QFileInfo(to).isSymLink()) {
        return i18n("“%1” already exists.", to);
    }

    QFile source(from);
    if (!source.open(QIODevice::ReadOnly)) {
        return i18n("Could not read “%1”: %2", fileName, source.errorString());
    }

    const QString targetFolder = QFileInfo(to).absolutePath();
    const QStorageInfo storage(targetFolder);
    if (storage.isValid() && storage.bytesAvailable() < source.size() + 64 * 1024 * 1024) {
        return i18n("Not enough free space for “%1” (needs %2).", fileName, KFormat().formatByteSize(source.size()));
    }

    // The real name never points at a partial copy; the temp file is
    // removed automatically on any early return.
    QTemporaryFile temp(targetFolder + u"/.kinoko-XXXXXX.part"_s);
    if (!temp.open()) {
        return i18n("Could not create a file in “%1”: %2", targetFolder, temp.errorString());
    }

    // Reflink (Btrfs/XFS): instant copy, e.g. between Btrfs subvolumes.
    const bool reflinked = ::ioctl(temp.handle(), FICLONE, source.handle()) == 0;

    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (reflinked) {
        if (progress) {
            progress(source.size());
        }
    } else {
        qint64 copied = 0;
        while (!source.atEnd()) {
            if (cancel && cancel->load()) {
                return i18n("Cancelled.");
            }
            const QByteArray chunk = source.read(chunkSize);
            if (chunk.isEmpty() && source.error() != QFile::NoError) {
                return i18n("Could not read “%1”: %2", fileName, source.errorString());
            }
            hash.addData(chunk);
            if (temp.write(chunk) != chunk.size()) {
                return i18n("Could not write “%1”: %2", to, temp.errorString());
            }
            copied += chunk.size();
            if (progress) {
                progress(copied);
            }
        }
    }

    if (!temp.flush() || ::fsync(temp.handle()) != 0) {
        return i18n("Could not write “%1”: %2", to, QString::fromLocal8Bit(std::strerror(errno)));
    }

    // A reflink is done by the file system itself; size is enough there.
    if (temp.size() != source.size()) {
        return i18n("The copy of “%1” has the wrong size.", fileName);
    }
    if (!reflinked && checksumFromDisk(temp.fileName(), cancel) != hash.result()) {
        return cancel && cancel->load() ? i18n("Cancelled.") : i18n("The copy of “%1” is damaged.", fileName);
    }

    temp.setFileTime(fromInfo.lastModified(), QFileDevice::FileModificationTime);
    temp.setPermissions(fromInfo.permissions());
    temp.close();

    const int error = renameNoReplace(temp.fileName(), to);
    if (error != 0) {
        return errorMessage(error, from, to); // temp is removed automatically
    }
    temp.setAutoRemove(false); // it's not a temporary file any more
    return {};
}

QString FileOps::moveFileAnywhere(const QString &from, const QString &to, const std::atomic_bool *cancel, const ProgressCallback &progress)
{
    const int error = renameNoReplace(from, to);
    if (error == 0) {
        if (progress) {
            progress(QFileInfo(to).size());
        }
        return {};
    }
    if (error != EXDEV) {
        return errorMessage(error, from, to);
    }

    const QString copyError = copyVerified(from, to, cancel, progress);
    if (!copyError.isEmpty()) {
        return copyError;
    }
    if (!QFile::remove(from)) {
        // Don't leave two copies behind.
        QFile::remove(to);
        return i18n("Could not remove “%1” after copying it, so it was left where it was.", QFileInfo(from).fileName());
    }
    return {};
}
