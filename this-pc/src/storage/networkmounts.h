// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "networklocations.h"

class QIODevice;

namespace NetworkMounts
{
struct MountTable {
    QHash<QString, NetworkLocations::Mount> network;
    QHash<QString, QString> types;
};

inline const auto fstabPath = QStringLiteral("/etc/fstab");

bool isSmb(const QString &type);
bool isSshfs(const QString &type);
QUrl address(const NetworkLocations::Drive &drive);
QString source(const NetworkLocations::Drive &drive, const QUrl &address);
QString settingsId(const NetworkLocations::Drive &drive);
MountTable readMountTable(QIODevice &input);
QList<NetworkLocations::Drive> readFstab();
QStringList systemdMountUnits(const QByteArray &output);
QList<NetworkLocations::Drive> readSystemdMounts(const QByteArray &output);
QList<NetworkLocations::Drive> mergeDefinitions(const QList<NetworkLocations::Drive> &fstab, const QList<NetworkLocations::Drive> &systemd);
}
