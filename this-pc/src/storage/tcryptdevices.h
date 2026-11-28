/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef TCRYPTDEVICES_H
#define TCRYPTDEVICES_H

#include "tcryptrequest.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>

namespace TcryptDevices
{
inline bool isBlockSource(const QString &source)
{
    return !TcryptRequest::blockAliasDirectory(source).isEmpty();
}

inline QString sysfsDevice(const QString &path)
{
    const auto device = QFileInfo(path).canonicalFilePath();
    if (device.isEmpty()) {
        return {};
    }
    return QFileInfo(QStringLiteral("/sys/class/block/") + QFileInfo(device).fileName()).canonicalFilePath();
}

inline bool hasBackingDevice(const QString &device, const QString &source = {})
{
    if (device.isEmpty()) {
        return false;
    }
    if (source.isEmpty() ? !QFileInfo::exists(device + QStringLiteral("/dm")) : device == source) {
        return true;
    }
    // Cascaded VeraCrypt ciphers can have intermediate device-mapper targets.
    QSet<QString> visited{device};
    QStringList pending{device};
    while (!pending.isEmpty()) {
        const QDir slaves(pending.takeLast() + QStringLiteral("/slaves"));
        for (const auto &slave : slaves.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            const auto path = slave.canonicalFilePath();
            if (path.isEmpty() || visited.contains(path)) {
                continue;
            }
            if (source.isEmpty() ? !QFileInfo::exists(path + QStringLiteral("/dm")) : path == source) {
                return true;
            }
            visited.insert(path);
            pending.append(path);
        }
    }
    return false;
}

inline bool isOwnedMapping(const QString &device, const QByteArray &name)
{
    QFile uuid(device + QStringLiteral("/dm/uuid"));
    return !device.isEmpty() && uuid.open(QIODevice::ReadOnly)
        && uuid.readLine().trimmed() == QByteArrayLiteral("CRYPT-TCRYPT-") + name;
}
}

#endif
