// SPDX-FileCopyrightText: 1998, 1999 Torben Weis <weis@kde.org>
// SPDX-FileCopyrightText: 1999, 2000 Preston Brown <pbrown@kde.org>
// SPDX-FileCopyrightText: 2000 Simon Hausmann <hausmann@kde.org>
// SPDX-FileCopyrightText: 2000 David Faure <faure@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "checksumcalculation.h"
#include <QFile>
#include <QFileInfo>
#ifdef Q_OS_UNIX
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace ExplorerExperience
{
// Based on the Checksums page in KDE KIO 6.13.0.
void calculateChecksum(QPromise<QByteArray> &promise, const QString &path, QCryptographicHash::Algorithm algorithm)
{
    if (promise.isCanceled()) {
        return;
    }

    QFile file(path);
#ifdef Q_OS_UNIX
    // Validate the opened inode, not an earlier pathname lookup. A replaced
    // FIFO must never block a thread-pool worker, even during cancellation.
    const auto encoded = QFile::encodeName(path);
    const int fd = ::open(encoded.constData(), O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOFOLLOW);
    struct stat info {};
    if (fd < 0 || ::fstat(fd, &info) != 0 || !S_ISREG(info.st_mode)
        || !file.open(fd, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle)) {
        if (fd >= 0) {
            ::close(fd);
        }
        promise.addResult(QByteArray());
        return;
    }
#else
    if (!QFileInfo(path).isFile() || !file.open(QIODevice::ReadOnly) || file.isSequential()) {
        promise.addResult(QByteArray());
        return;
    }
#endif

    QCryptographicHash hash(algorithm);
    QByteArray buffer(256 * 1024, Qt::Uninitialized);
    while (!promise.isCanceled()) {
        const auto size = file.read(buffer.data(), buffer.size());
        if (size < 0) {
            promise.addResult(QByteArray());
            return;
        }
        if (size == 0) {
            promise.addResult(hash.result().toHex());
            return;
        }
        hash.addData(QByteArrayView(buffer.constData(), size));
    }
}

}
