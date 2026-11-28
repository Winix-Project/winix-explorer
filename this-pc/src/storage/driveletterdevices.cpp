// SPDX-License-Identifier: GPL-2.0-or-later

#include "driveletterdevices.h"
#include "networklocations.h"
#include "registeredvolumes.h"
#include "storagedevice.h"

#include <KFilePlacesModel>
#include <KLocalizedString>

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QStorageInfo>
#include <Solid/Block>
#include <Solid/GenericInterface>
#include <Solid/OpticalDisc>
#include <Solid/OpticalDrive>
#include <Solid/StorageAccess>
#include <Solid/StorageVolume>

#include <utility>

namespace DriveLetterDevices
{
namespace
{
QString stableId(const QString &identity)
{
    if (identity.isEmpty()) {
        return {};
    }
    return QString::fromLatin1(QCryptographicHash::hash(identity.toUtf8(), QCryptographicHash::Sha256).toHex());
}

QString deviceName(const QString &path)
{
    return path.startsWith(QLatin1String("/dev/")) ? QFileInfo(path).fileName() : QString();
}

QString blockPath(const QString &path)
{
    if (!path.startsWith(QLatin1String("/dev/"))) {
        return {};
    }
    const auto canonical = QFileInfo(path).canonicalFilePath();
    return canonical.isEmpty() ? path : canonical;
}

Solid::Device deviceAt(const QList<Solid::Device> &devices, const QString &path)
{
    for (const auto &device : devices) {
        const auto *block = device.as<Solid::Block>();
        if (block && blockPath(block->device()) == path) {
            return device;
        }
    }
    return Solid::Device();
}

Solid::Device backingDevice(const Solid::Device &device)
{
    const auto *volume = device.as<Solid::StorageVolume>();
    const auto backing = volume ? volume->encryptedContainer() : Solid::Device();
    return backing.isValid() ? backing : device;
}

QString filesystemName(const Solid::Device &device, const QString &fallback)
{
    QString label;
    const auto *properties = device.as<Solid::GenericInterface>();
    const auto currentLabel = properties ? properties->property(QStringLiteral("IdLabel")) : QVariant();
    if (currentLabel.isValid()) {
        label = currentLabel.toString();
    } else if (const auto *volume = device.as<Solid::StorageVolume>()) {
        label = volume->label();
    }
    return label.trimmed().isEmpty() ? fallback : label;
}

struct BlockLocation {
    QString disk;
    int partition = 0;
};

BlockLocation physicalLocation(const QString &path)
{
#ifdef Q_OS_LINUX
    // Follow a single backing device through dm-crypt or LVM. A multi-disk
    // mapping has no single physical disk to prioritize or group under.
    QString name = deviceName(path);
    QSet<QString> visited;
    while (!name.isEmpty() && !visited.contains(name)) {
        visited.insert(name);
        const QFileInfo node(QStringLiteral("/sys/class/block/") + name);
        const auto sysPath = node.canonicalFilePath();
        if (sysPath.isEmpty()) {
            return {};
        }
        QFile number(sysPath + QStringLiteral("/partition"));
        if (number.open(QIODevice::ReadOnly)) {
            return {QFileInfo(QFileInfo(sysPath).absolutePath()).fileName(), number.readAll().trimmed().toInt()};
        }
        const auto slaves = QDir(sysPath + QStringLiteral("/slaves")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        if (slaves.isEmpty() && !sysPath.startsWith(QLatin1String("/sys/devices/virtual/"))) {
            return {name, 0};
        }
        if (slaves.size() != 1) {
            break;
        }
        name = slaves.constFirst();
    }
#else
    Q_UNUSED(path)
#endif
    return {};
}

QHash<QString, QString> stableDeviceLinks()
{
    QHash<QString, QString> links;
    const QDir directory(QStringLiteral("/dev/disk/by-id"));
    for (const auto &entry : directory.entryInfoList(QDir::Files | QDir::System, QDir::Name)) {
        const auto name = entry.fileName();
        if (!entry.isSymLink() || name.startsWith(QLatin1String("dm-name-")) || name.startsWith(QLatin1String("md-name-"))) {
            continue;
        }
        const auto target = entry.canonicalFilePath();
        if (!target.isEmpty() && !links.contains(target)) {
            links.insert(target, name);
        }
    }
    return links;
}

bool isDataVolume(const Solid::Device &device, const QUrl &url)
{
    const auto *volume = device.as<Solid::StorageVolume>();
    if (!volume || volume->isIgnored() || !device.is<Solid::StorageAccess>() || device.is<Solid::OpticalDrive>() || device.is<Solid::OpticalDisc>()
        || (volume->usage() != Solid::StorageVolume::FileSystem && volume->usage() != Solid::StorageVolume::Encrypted)) {
        return false;
    }

    const auto path = url.toLocalFile();
    const auto *properties = device.as<Solid::GenericInterface>();
    const auto type = properties ? properties->property(QStringLiteral("Type")).toString().toLower() : QString();
    return path != QLatin1String("/boot") && path != QLatin1String("/boot/efi")
        && type != QLatin1String("c12a7328-f81f-11d2-ba4b-00a0c93ec93b") // EFI
        && type != QLatin1String("e3c9e316-0b5c-4db8-817d-f92df00215ae") // MSR
        && type != QLatin1String("de94bba4-06d1-4d40-a16a-bfd50179d6ac") // Windows Recovery
        && type != QLatin1String("0xef") && type != QLatin1String("0x27");
}

QString hardwareId(Solid::Device device, int partition, const QString &link)
{
    for (; device.isValid(); device = device.parent()) {
        const auto *properties = device.as<Solid::GenericInterface>();
        if (!properties || !device.is<Solid::StorageDrive>()) {
            continue;
        }
        const auto wwn = properties->property(QStringLiteral("WWN")).toString();
        const auto serial = properties->property(QStringLiteral("Serial")).toString();
        if (!wwn.isEmpty()) {
            return QStringLiteral("wwn:%1:%2").arg(wwn).arg(partition);
        }
        if (!serial.isEmpty()) {
            return QStringLiteral("serial:%1:%2:%3").arg(properties->property(QStringLiteral("Model")).toString(), serial).arg(partition);
        }
    }
    return link;
}

QString nativeId(const Solid::Device &device, int partitionNumber, const QString &hardwareLink)
{
    const auto *volume = device.as<Solid::StorageVolume>();
    const auto uuid = volume ? volume->uuid() : QString();
    const auto *properties = device.as<Solid::GenericInterface>();
    const auto partition = properties ? properties->property(QStringLiteral("UUID")).toString() : QString();
    const auto hardware = hardwareId(device, partitionNumber, hardwareLink);
    if (uuid.isEmpty() && partition.isEmpty() && hardware.isEmpty()) {
        return {};
    }
    // Retain the physical discriminator even when no clone is currently present.
    // A clone of a filesystem and its partition table on another disk must not
    // inherit the original disk's saved letter.
    return stableId(QStringLiteral("block\n%1\n%2\n%3").arg(uuid.toLower(), partition.toLower(), hardware));
}
}

Inventory discover(const KFilePlacesModel &places, const RegisteredVolumes &registered, const NetworkLocations &networkLocations)
{
    const auto rootDevicePath = QString::fromLocal8Bit(QStorageInfo::root().device());
    const auto rootPath = blockPath(rootDevicePath);
    const auto rootDisk = physicalLocation(rootPath).disk;
    const QStorageInfo homeMount(QStringLiteral("/home"));
    const auto homePath = blockPath(QString::fromLocal8Bit(homeMount.device()));
    const bool separateHome = homeMount.rootPath() == QLatin1String("/home") && !homePath.isEmpty() && homePath != rootPath;

    const auto blockDevices = Solid::Device::listFromType(Solid::DeviceInterface::Block);
    const auto rootDevice = deviceAt(blockDevices, rootPath);
    const auto homeDevice = separateHome ? deviceAt(blockDevices, homePath) : Solid::Device();
    const auto rootBacking = backingDevice(rootDevice);
    const auto *rootBlock = rootBacking.as<Solid::Block>();
    const auto rootBackingPath = rootBlock ? blockPath(rootBlock->device()) : rootPath;
    const auto hardwareIds = stableDeviceLinks();
    const auto rootName = filesystemName(rootDevice, i18nc("@item system volume", "System"));
    QHash<QString, DriveLetters::Label> labels{{systemId, {systemId, rootPath.isEmpty() ? QString() : rootDevicePath, rootName}}};
    QHash<QString, QString> names{{systemId, rootName}};
    QHash<QString, DriveLetters::Label> byBlock;
    QList<DriveLetters::Volume> volumes;
    const auto add = [&](QString id, const QString &path, const QString &reportedPath, const Solid::Device &device, const QString &name, bool home) {
        auto location = physicalLocation(path);
        if (const auto *properties = device.as<Solid::GenericInterface>(); location.partition == 0 && properties) {
            location.partition = properties->property(QStringLiteral("Number")).toInt();
        }
        if (id.isEmpty()) {
            id = nativeId(device, location.partition, hardwareIds.value(path));
        }
        const DriveLetters::Label label{id, reportedPath, home ? name : QString()};
        if (!id.isEmpty()) {
            volumes.append({id, location.disk, location.partition, home, !rootDisk.isEmpty() && location.disk == rootDisk, StorageDevice::isRemovable(device)});
            names.insert(id, name);
        }
        if (!path.isEmpty()) {
            byBlock.insert(path, label);
        }
        return label;
    };

    if (separateHome) {
        const auto storage = backingDevice(homeDevice);
        if (const auto *block = storage.as<Solid::Block>()) {
            const auto path = blockPath(block->device());
            const auto name = filesystemName(homeDevice, i18nc("@item independent home volume", "Home"));
            labels.insert(homeKey, add({}, path, block->device(), storage, name, true));
        }
    }

    for (const auto &registration : registered.volumes()) {
        const auto &device = registration.sourceDevice;
        const auto *block = device.as<Solid::Block>();
        const auto path = block ? blockPath(block->device()) : QString();
        const auto label = !path.isEmpty() && byBlock.contains(path)
            ? byBlock.value(path)
            : add(stableId(QStringLiteral("registration\n") + registration.id),
                  path,
                  block ? block->device() : QString(),
                  device,
                  registration.name,
                  false);
        labels.insert(QStringLiteral("registration:") + registration.id, label);
    }

    for (int row = 0; row < places.rowCount(); ++row) {
        const auto index = places.index(row, 0);
        const auto device = places.deviceForIndex(index);
        if (const auto id = RegisteredVolumes::mappingId(device); !id.isEmpty()) {
            if (!RegisteredVolumes::isDetachedMapping(device)) {
                if (const auto registration = labels.constFind(QStringLiteral("registration:") + id); registration != labels.cend()) {
                    const auto label = registration.value();
                    labels.insert(device.udi(), label);
                }
            }
            continue;
        }
        const auto storage = backingDevice(device);
        const auto *block = storage.as<Solid::Block>();
        if (!block) {
            continue;
        }
        const auto path = blockPath(block->device());
        if (path.isEmpty()) {
            continue;
        }
        const auto url = places.url(index);
        DriveLetters::Label label;
        if (path == rootPath || path == rootBackingPath || url == QUrl::fromLocalFile(QStringLiteral("/"))) {
            label = labels.value(systemId);
        } else if (byBlock.contains(path)) {
            label = byBlock.value(path);
        } else {
            if (path.startsWith(QLatin1String("/dev/loop")) || !isDataVolume(storage, url)) {
                continue;
            }
            label = add({}, path, block->device(), storage, device.displayName(), false);
        }
        labels.insert(device.udi(), label);
    }

    // Unrecognised USB partitions have no Places row or filesystem UUID. Their
    // partition UUID and hardware identity still provide a persistent letter ID.
    for (const auto &candidate : registered.availableDevices(true)) {
        const auto &device = candidate.sourceDevice;
        const auto *block = device.as<Solid::Block>();
        if (block && !labels.contains(device.udi())) {
            const auto path = blockPath(block->device());
            labels.insert(device.udi(), byBlock.contains(path) ? byBlock.value(path)
                : add({}, path, block->device(), device, device.description(), false));
        }
    }

    for (const auto &location : networkLocations.locations()) {
        volumes.append({location.id, {}});
        names.insert(location.id, location.name);
    }

    QStringList mountIds;
    for (const auto &drive : networkLocations.drives()) {
        names.insert(drive.id, networkLocations.displayName(drive));
        if (drive.saved) {
            volumes.append({drive.id, {}});
        } else {
            mountIds.append(drive.id);
        }
    }

    return {std::move(labels), std::move(names), std::move(volumes), std::move(mountIds), {rootDevice, homeDevice}};
}
}
