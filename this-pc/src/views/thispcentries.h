// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "plugins/thispcplugin.h"
#include "storage/driveletters.h"

#include <KFilePlacesModel>
#include <QIcon>
#include <QPersistentModelIndex>
#include <QSet>

class FolderSettings;
class NetworkLocations;
class RegisteredVolumes;

namespace ThisPc
{
enum class EntryKind { Folder, System, Device, RegisteredVolume, UnknownPartition, NetworkShortcut, NetworkDrive };

struct Entry {
    EntryKind kind;
    QString id;
    QString name;
    QIcon icon;
    QUrl url;
    QString status;
    QString encryption;
    bool locked = false;
    DriveLetters::Label driveLabel = {};
    QPersistentModelIndex device = {};
    QPersistentModelIndex deviceActions = {};
    QString networkSource = {};
};

struct StorageEntries {
    QList<Entry> drives;
    QList<Entry> removable;
    QSet<QString> displayedDevices;
};

bool isDeviceGroup(KFilePlacesModel::GroupType group);
QList<Entry> folderEntries(const FolderSettings &settings, const WinixExplorer::LocationPage::Presentation &presentation);
QList<Entry> networkEntries(const NetworkLocations &network, const WinixExplorer::LocationPage::Presentation &presentation);
StorageEntries storageEntries(const KFilePlacesModel *places, const DriveLetters &letters, const RegisteredVolumes &registered,
                              const WinixExplorer::LocationPage::Presentation &presentation);
}
