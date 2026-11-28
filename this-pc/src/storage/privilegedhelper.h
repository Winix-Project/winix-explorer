// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QDir>
#include <QFileInfo>

namespace PrivilegedHelper
{
inline QString trustedExecutable(const QString &path)
{
    const QFileInfo file(path);
    const auto writable = QFile::WriteGroup | QFile::WriteOther;
    if (!file.isAbsolute() || file.isSymLink() || !file.isFile() || !file.isExecutable() || file.ownerId() != 0
        || (file.permissions() & writable)) {
        return {};
    }
    for (auto directory = file.dir(); ; directory.cdUp()) {
        const QFileInfo entry(directory.absolutePath());
        if (entry.isSymLink() || !entry.isDir() || entry.ownerId() != 0 || (entry.permissions() & writable)) {
            return {};
        }
        if (directory.isRoot()) {
            return file.absoluteFilePath();
        }
    }
}
}
