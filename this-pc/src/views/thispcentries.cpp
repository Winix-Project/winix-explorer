// SPDX-License-Identifier: GPL-2.0-or-later

#include "thispcentries.h"
#include "storage/driveencryptionstate.h"
#include "storage/foldersettings.h"
#include "storage/networklocations.h"
#include "storage/registeredvolumes.h"
#include "storage/storagedevice.h"

#include <KLocalizedString>
#include <KProtocolInfo>
#include <QDir>

namespace ThisPc
{
namespace
{
QString encryptionDescription(const QString &format, const Solid::Device &storage = Solid::Device())
{
    const auto type = format.toLower();
    QString name;
    if (type == QLatin1String("veracrypt")) {
        name = QStringLiteral("VeraCrypt");
    } else if (type == QLatin1String("truecrypt")) {
        name = QStringLiteral("TrueCrypt");
    } else if (type == QLatin1String("bitlocker") || type == QLatin1String("crypto_bitlk")) {
        name = QStringLiteral("BitLocker");
    } else if (type == QLatin1String("crypto_luks")) {
        name = QStringLiteral("LUKS");
        if (const auto *properties = storage.as<Solid::GenericInterface>()) {
            const auto version = properties->property(DriveEncryption::versionProperty).toString();
            if (version == QLatin1String("1") || version == QLatin1String("2")) {
                name += version;
            }
        }
    } else if (type == QLatin1String("crypto_tcrypt")) {
        name = QStringLiteral("VeraCrypt / TrueCrypt");
    }
    return name.isEmpty() ? i18nc("@info:status unknown encryption type", "Encrypted")
                          : i18nc("@info:status storage encryption type", "Encrypted with %1", name);
}

QString networkDriveStatus(NetworkLocations::State state)
{
    switch (state) {
    case NetworkLocations::State::Missing:
        return {};
    case NetworkLocations::State::New:
    case NetworkLocations::State::Disconnected:
        return i18nc("@info:status network drive", "Disconnected");
    case NetworkLocations::State::Mounted:
        return i18nc("@info:status mounted network share", "Mounted");
    case NetworkLocations::State::Unavailable:
        return i18nc("@info:status network drive", "Unavailable");
    case NetworkLocations::State::Occupied:
        return i18nc("@info:status network drive", "Mount point in use");
    case NetworkLocations::State::Connecting:
        return i18nc("@info:status network drive", "Connecting…");
    case NetworkLocations::State::Disconnecting:
        return i18nc("@info:status network drive", "Disconnecting…");
    case NetworkLocations::State::Reconnecting:
        return i18nc("@info:status network drive", "Reconnecting…");
    }
    Q_UNREACHABLE();
}

}

bool isDeviceGroup(KFilePlacesModel::GroupType group)
{
    return group == KFilePlacesModel::DevicesType || group == KFilePlacesModel::RemovableDevicesType;
}

QList<Entry> folderEntries(const FolderSettings &settings, const WinixExplorer::LocationPage::Presentation &presentation)
{
    QList<Entry> entries;
    for (const auto &folder : settings.visibleFolders()) {
        auto icon = presentation.icon(folder.builtInIcon.isEmpty() ? QStringLiteral("folder") : folder.builtInIcon);
        if (folder.icon == FolderSettings::defaultIcon) {
            icon = presentation.icon(QStringLiteral("folder"));
        } else if (!folder.icon.isEmpty()) {
            icon = QIcon::fromTheme(folder.icon, icon);
        }
        entries.append({EntryKind::Folder, folder.key, folder.name, icon, QUrl::fromLocalFile(folder.path), {}, {}});
    }
    return entries;
}

QList<Entry> networkEntries(const NetworkLocations &network, const WinixExplorer::LocationPage::Presentation &presentation)
{
    QList<Entry> entries;
    const auto icon = presentation.icon(QStringLiteral("network-drive"));
    for (const auto &location : network.locations()) {
        const auto state = network.shortcutUnavailable(location.id) ? NetworkLocations::State::Unavailable : NetworkLocations::State::Missing;
        entries.append({EntryKind::NetworkShortcut, location.id, location.name, icon, location.url, networkDriveStatus(state), {}, false,
                        {location.id, {}}, {}, {}, location.url.toDisplayString(QUrl::RemovePassword)});
    }
    for (const auto &drive : network.drives()) {
        const auto state = network.state(drive);
        const auto url = state == NetworkLocations::State::Mounted ? QUrl::fromLocalFile(drive.path) : QUrl();
        const auto source = url.isEmpty() ? drive.source + QLatin1Char('\n') + drive.path : drive.source;
        entries.append({EntryKind::NetworkDrive, drive.id, network.displayName(drive), icon, url, networkDriveStatus(state), {}, false,
                        {drive.id, {}}, {}, {}, source});
    }
    return entries;
}

StorageEntries storageEntries(const KFilePlacesModel *places, const DriveLetters &letters, const RegisteredVolumes &registered,
                              const WinixExplorer::LocationPage::Presentation &presentation)
{
    const QUrl root = QUrl::fromLocalFile(QDir::rootPath());
    const QUrl rootKey = root.adjusted(QUrl::StripTrailingSlash);
    const auto system = letters.system();
    const auto homeDrive = letters.home();
    StorageEntries result;
    auto &drives = result.drives;
    auto &removable = result.removable;
    auto &seenStorageDevices = result.displayedDevices;
    drives.append({EntryKind::System, QStringLiteral("/"), system.preferredName,
                   presentation.icon(QStringLiteral("drive-harddisk-root")), root, {}, {}, false, system});
    QSet<QUrl> seenDeviceUrls{rootKey};
    const auto homeUrl = QUrl::fromLocalFile(QStringLiteral("/home"));
    const qsizetype homeRow = drives.size();
    if (!homeDrive.devicePath.isEmpty()) {
        drives.append({EntryKind::System, QStringLiteral("/home"), homeDrive.preferredName,
                       presentation.icon(QStringLiteral("drive-harddisk")), homeUrl, {}, {}, false, homeDrive});
        seenDeviceUrls.insert(homeUrl);
    }
    for (const auto &volume : registered.volumes()) {
        const QString icon = volume.unlocked ? QStringLiteral("encrpyted-unlocked-drive") : QStringLiteral("encrpyted-locked-drive");
        QString status;
        if (volume.busy) {
            status = i18nc("@info:status storage device", "Please wait…");
        } else if (volume.unlocked && volume.mountUrl.isEmpty()) {
            status = i18nc("@info:status storage device", "Not mounted");
        }
        auto &entries = StorageDevice::isRemovable(volume.sourceDevice) ? removable : drives;
        QPersistentModelIndex mappedPlace;
        if (volume.unlocked && places) {
            for (int row = 0; row < places->rowCount(); ++row) {
                const auto index = places->index(row, 0);
                if (places->isDevice(index) && RegisteredVolumes::mappingId(places->deviceForIndex(index)) == volume.id) {
                    mappedPlace = index;
                    break;
                }
            }
        }
        entries.append({EntryKind::RegisteredVolume, volume.id, volume.name, presentation.icon(icon), volume.mountUrl,
                        status, encryptionDescription(volume.format), !volume.unlocked, letters.forRegistration(volume.id), mappedPlace});
        if (volume.sourceDevice.isValid()) {
            seenStorageDevices.insert(volume.sourceDevice.udi());
        }
        if (volume.mountUrl.isLocalFile()) {
            seenDeviceUrls.insert(volume.mountUrl.adjusted(QUrl::StripTrailingSlash));
        }
    }
    if (places) {
        for (int row = 0; row < places->rowCount(); ++row) {
            const auto index = places->index(row, 0);
            const auto group = places->groupType(index);
            if (!isDeviceGroup(group)) {
                continue;
            }
            const Solid::Device device = places->deviceForIndex(index);
            if (!RegisteredVolumes::mappingId(device).isEmpty()) {
                continue;
            }
            const auto label = letters.forDevice(device);
            const QUrl url = places->url(index);
            const auto urlKey = url.adjusted(QUrl::StripTrailingSlash);
            if (urlKey == rootKey) {
                drives.front().deviceActions = index;
                continue;
            }
            if (!homeDrive.devicePath.isEmpty() && urlKey == homeUrl) {
                drives[homeRow].deviceActions = index;
                continue;
            }
            if (label.id == system.id || (!homeDrive.devicePath.isEmpty() && label == homeDrive)) {
                continue;
            }
            const auto *access = device.as<Solid::StorageAccess>();
            const bool mounted = access && access->isAccessible();
            if ((!access && (!url.isValid() || !KProtocolInfo::isKnownProtocol(url.scheme()))) || (mounted && !url.isLocalFile())) {
                continue;
            }
            const auto *volume = device.as<Solid::StorageVolume>();
            const auto container = volume ? volume->encryptedContainer() : Solid::Device();
            // The unlocked mapping can appear in Places alongside its encrypted partition.
            const auto &storage = container.isValid() ? container : device;
            if ((access && seenStorageDevices.contains(storage.udi())) || (url.isValid() && seenDeviceUrls.contains(urlKey))) {
                continue;
            }
            seenStorageDevices.insert(storage.udi());
            if (url.isValid()) {
                seenDeviceUrls.insert(urlKey);
            }
            QIcon icon = index.data(WinixExplorer::SidebarIconRole).value<QIcon>();
            if (icon.isNull()) {
                icon = index.data(Qt::DecorationRole).value<QIcon>();
            }
            const auto encryptionState = DriveEncryption::state(device);
            const bool locked = encryptionState == DriveEncryption::State::Locked;
            QString status;
            if (access) {
                const auto accessibility = places->deviceAccessibility(index);
                if (accessibility == KFilePlacesModel::SetupInProgress || accessibility == KFilePlacesModel::TeardownInProgress) {
                    status = i18nc("@info:status storage device", "Please wait…");
                } else if (!mounted && !locked) {
                    status = i18nc("@info:status storage device", "Not mounted");
                }
            }
            QString encryption;
            if (encryptionState != DriveEncryption::State::Unencrypted) {
                const auto *encrypted = storage.as<Solid::StorageVolume>();
                encryption = encryptionDescription(encrypted ? encrypted->fsType() : QString(), storage);
            }
            const bool isRemovable = !access || group == KFilePlacesModel::RemovableDevicesType || StorageDevice::isRemovable(storage);
            auto &entries = isRemovable ? removable : drives;
            const auto originalName = index.data(WinixExplorer::OriginalLabelRole);
            const auto name = originalName.isValid() ? originalName.toString() : places->text(index);
            const QString id = access ? storage.udi() : urlKey.toString();
            entries.append({EntryKind::Device, id, name, icon, url, status, encryption, locked, label,
                            access ? QPersistentModelIndex(index) : QPersistentModelIndex(),
                            access ? QPersistentModelIndex() : QPersistentModelIndex(index)});
        }
    }

    for (const auto &candidate : registered.availableDevices(true)) {
        if (!seenStorageDevices.contains(candidate.sourceDevice.udi())) {
            const QString status = candidate.busy ? i18nc("@info:status storage device", "Please wait…")
                                                  : i18nc("@info:status storage device", "Unknown partition");
            const auto label = letters.forDevice(candidate.sourceDevice);
            const auto name = label.id.isEmpty() ? candidate.name : candidate.sourceDevice.description();
            removable.append({EntryKind::UnknownPartition, candidate.source, name,
                              presentation.icon(QStringLiteral("drive-unmounted")), {}, status, {}, false,
                              label});
            seenStorageDevices.insert(candidate.sourceDevice.udi());
        }
    }
    return result;
}
}
