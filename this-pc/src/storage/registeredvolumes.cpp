/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "registeredvolumes.h"

#include "encryptedvolumehelper.h"
#include "tcryptdevices.h"

#include <KConfigGroup>
#include <KLocalizedString>
#include <KSharedConfig>

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTimer>
#include <QUuid>

#include <Solid/Block>
#include <Solid/Device>
#include <Solid/DeviceNotifier>
#include <Solid/GenericInterface>
#include <Solid/OpticalDrive>
#include <Solid/StorageAccess>
#include <Solid/StorageDrive>
#include <Solid/StorageVolume>

#include <algorithm>

#ifdef Q_OS_UNIX
#include <unistd.h>
#endif

namespace
{
const auto usageProperty = QStringLiteral("IdUsage");

KConfigGroup registrations()
{
    return KSharedConfig::openConfig()->group(QStringLiteral("This PC Encrypted Volumes"));
}

QString registrationForSource(const QString &source)
{
    const auto group = registrations();
    const QString canonical = QFileInfo(source).canonicalFilePath();
    for (const auto &id : group.groupList()) {
        const QString existing = group.group(id).readEntry("Source", QString());
        if (existing == source || (!canonical.isEmpty() && QFileInfo(existing).canonicalFilePath() == canonical)) {
            return id;
        }
    }
    return {};
}

void saveRegistration(const RegisteredVolumes::Volume &volume)
{
    auto item = registrations().group(volume.id);
    item.writeEntry("Name", volume.name);
    item.writeEntry("Source", volume.source);
    item.writeEntry("Format", volume.format);
    item.sync();
}

bool knownTcryptFormat(const QString &format)
{
    return format == QLatin1String("veracrypt") || format == QLatin1String("truecrypt");
}

bool isUsbPartition(const Solid::Device &device, const Solid::GenericInterface &properties)
{
    if (properties.property(QStringLiteral("Number")).toUInt() == 0 || properties.property(QStringLiteral("HintSystem")).toBool()
        || !properties.property(QStringLiteral("IdType")).toString().isEmpty()) {
        return false;
    }
    for (auto parent = device.parent(); parent.isValid(); parent = parent.parent()) {
        if (const auto *drive = parent.as<Solid::StorageDrive>()) {
            return drive->bus() == Solid::StorageDrive::Usb;
        }
    }
    return false;
}

Solid::Device deviceForPath(const QString &path)
{
    if (!path.isEmpty()) {
        for (const auto &device : Solid::Device::listFromType(Solid::DeviceInterface::Block)) {
            const auto *block = device.as<Solid::Block>();
            if (block && (block->device() == path || QFileInfo(block->device()).canonicalFilePath() == path)) {
                return device;
            }
        }
    }
    return Solid::Device();
}

QDBusMessage filesystemCall(const QString &udi, const QString &method, const QVariantMap &options = {})
{
    auto message = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.UDisks2"), udi, QStringLiteral("org.freedesktop.UDisks2.Filesystem"), method);
    message << options;
    return message;
}
}

RegisteredVolumes &RegisteredVolumes::instance()
{
    static RegisteredVolumes volumes;
    return volumes;
}

RegisteredVolumes::RegisteredVolumes()
{
    const auto deviceChanged = [this] {
        Q_EMIT changed();
        QTimer::singleShot(0, this, &RegisteredVolumes::unmountDisconnectedVolumes);
    };
    connect(Solid::DeviceNotifier::instance(), &Solid::DeviceNotifier::deviceAdded, this, deviceChanged);
    connect(Solid::DeviceNotifier::instance(), &Solid::DeviceNotifier::deviceRemoved, this, deviceChanged);
    QDBusConnection::systemBus().connect(QStringLiteral("org.freedesktop.UDisks2"),
                                        QString(),
                                        QStringLiteral("org.freedesktop.DBus.Properties"),
                                        QStringLiteral("PropertiesChanged"),
                                        {QStringLiteral("org.freedesktop.UDisks2.Block")},
                                        QString(),
                                        this,
                                        SLOT(blockPropertiesChanged(QString, QVariantMap, QStringList)));
    QTimer::singleShot(0, this, &RegisteredVolumes::unmountDisconnectedVolumes);
}

void RegisteredVolumes::blockPropertiesChanged(const QString &, const QVariantMap &changedProperties, const QStringList &invalidatedProperties)
{
    if (changedProperties.contains(usageProperty) || invalidatedProperties.contains(usageProperty)) {
        Q_EMIT changed();
    }
}

QString RegisteredVolumes::mappedDevice(const QString &id)
{
#ifdef Q_OS_UNIX
    return QStringLiteral("/dev/mapper/winixexplorer-tcrypt-%1-%2").arg(getuid()).arg(id);
#else
    Q_UNUSED(id);
    return {};
#endif
}

QString RegisteredVolumes::mappingId(const Solid::Device &device)
{
    const auto *properties = device.as<Solid::GenericInterface>();
    if (!properties) {
        return {};
    }
    const auto prefix = QFile::encodeName(mappedDevice({}));
    auto path = properties->property(QStringLiteral("PreferredDevice")).toByteArray();
    if (path.endsWith('\0')) {
        path.chop(1);
    }
    if (prefix.isEmpty() || !path.startsWith(prefix)) {
        return {};
    }
    const auto id = path.mid(prefix.size());
    const auto uuid = QUuid::fromString(id);
    return !uuid.isNull() && uuid.toByteArray(QUuid::WithoutBraces) == id ? QString::fromLatin1(id) : QString();
}

bool RegisteredVolumes::isDetachedMapping(const Solid::Device &device)
{
    const QString id = mappingId(device);
    return !id.isEmpty() && !TcryptDevices::hasBackingDevice(TcryptDevices::sysfsDevice(mappedDevice(id)));
}

RegisteredVolumes::Volume RegisteredVolumes::volume(const QString &id) const
{
    Volume result = m_discoveries.value(id);
    if (result.id.isEmpty()) {
        const KConfigGroup group = registrations().group(id);
        result.id = id;
        result.name = group.readEntry("Name", QString());
        result.source = group.readEntry("Source", QString());
        result.format = group.readEntry("Format", QString());
    }
    const auto source = QFileInfo(result.source).canonicalFilePath();
    const auto mapping = QFileInfo(mappedDevice(id)).canonicalFilePath();
    result.sourceAvailable = !source.isEmpty();
    result.busy = m_operations.contains(id);
    if (TcryptDevices::isBlockSource(result.source)) {
        const auto backing = TcryptDevices::sysfsDevice(source);
        result.sourceDevice = deviceForPath(source);
        result.sourceAvailable = !backing.isEmpty() && result.sourceDevice.isValid();
        result.unlocked = result.sourceAvailable && !mapping.isEmpty()
            && TcryptDevices::hasBackingDevice(TcryptDevices::sysfsDevice(mapping), backing);
        // A format can change the partition's contents while its stable path still resolves.
        const auto *properties = result.sourceDevice.as<Solid::GenericInterface>();
        if (!result.unlocked && properties && !properties->property(usageProperty).toString().isEmpty()) {
            result.sourceAvailable = false;
        }
    } else {
        result.unlocked = !mapping.isEmpty();
    }
    if (result.unlocked) {
        const auto device = deviceForPath(mapping);
        const auto *access = device.as<Solid::StorageAccess>();
        if (access && access->isAccessible() && !access->filePath().isEmpty()) {
            result.mountUrl = QUrl::fromLocalFile(access->filePath());
        }
    }
    return result;
}

QList<RegisteredVolumes::Volume> RegisteredVolumes::volumes() const
{
    QList<Volume> result;
    for (const auto &id : registrations().groupList()) {
        if (const QUuid uuid(id); uuid.isNull() || uuid.toString(QUuid::WithoutBraces) != id) {
            continue;
        }
        const auto item = volume(id);
        if (item.sourceAvailable || (!TcryptDevices::isBlockSource(item.source) && (item.unlocked || item.busy))) {
            result.append(item);
        }
    }
    for (const auto &discovery : m_discoveries) {
        // Keep a way to lock a temporary mapping if mount rollback failed.
        if (const auto item = volume(discovery.id); !item.busy && item.unlocked) {
            result.append(item);
        }
    }
    return result;
}

void RegisteredVolumes::unmountDisconnectedVolumes()
{
    const auto mappings = QDir(QStringLiteral("/dev/mapper")).entryList({QFileInfo(mappedDevice({})).fileName() + QLatin1Char('*')}, QDir::Files | QDir::System);
    for (const auto &mapping : mappings) {
        const auto id = mapping.last(36);
        const auto uuid = QUuid::fromString(id);
        if (!uuid.isNull() && uuid.toString(QUuid::WithoutBraces) == id && QFileInfo(mappedDevice(id)).fileName() == mapping) {
            unmountDisconnectedVolume(id);
        }
    }
}

void RegisteredVolumes::unmountDisconnectedVolume(const QString &id, const QString &mountPath)
{
    if (m_disconnectedUnmounts.contains(id)) {
        return;
    }
    const auto mapping = mappedDevice(id);
    const auto sysfs = TcryptDevices::sysfsDevice(mapping);
    if (sysfs.isEmpty() || TcryptDevices::hasBackingDevice(sysfs)) {
        return;
    }
    const auto device = deviceForPath(QFileInfo(mapping).canonicalFilePath());
    const auto *access = device.as<Solid::StorageAccess>();
    if (!access || (mountPath.isEmpty() && !access->isAccessible())) {
        return;
    }
    m_disconnectedUnmounts.insert(id);
    const auto path = mountPath.isEmpty() ? access->filePath() : mountPath;
    if (!path.isEmpty()) {
        Q_EMIT sourceDisconnected(path);
    }
    const auto call = filesystemCall(device.udi(), QStringLiteral("Unmount"), {{QStringLiteral("auth.no_user_interaction"), true}});
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, id, watcher] {
        watcher->deleteLater();
        m_disconnectedUnmounts.remove(id);
        Q_EMIT changed();
    });
}

QList<RegisteredVolumes::Candidate> RegisteredVolumes::availableDevices(bool usbPartitionsOnly) const
{
    QHash<QString, QString> stablePaths;
    for (const auto &directory : {QStringLiteral("/dev/disk/by-partuuid"), QStringLiteral("/dev/disk/by-id")}) {
        for (const auto &link : QDir(directory).entryInfoList(QDir::Files | QDir::System | QDir::NoDotAndDotDot)) {
            if (link.isSymLink()) {
                stablePaths.insert(link.canonicalFilePath(), link.absoluteFilePath());
            }
        }
    }

    QList<Candidate> result;
    for (const auto &device : Solid::Device::listFromType(Solid::DeviceInterface::Block)) {
        const auto *block = device.as<Solid::Block>();
        const auto *properties = device.as<Solid::GenericInterface>();
        const auto *volume = device.as<Solid::StorageVolume>();
        if (!block || !properties || properties->property(QStringLiteral("HintIgnore")).toBool()
            || !properties->property(usageProperty).toString().isEmpty() || device.is<Solid::StorageAccess>()
            || (volume && volume->usage() == Solid::StorageVolume::PartitionTable)
            || properties->property(QStringLiteral("Size")).toULongLong() == 0
            || (usbPartitionsOnly && !isUsbPartition(device, *properties))) {
            continue;
        }
        const QString source = stablePaths.value(QFileInfo(block->device()).canonicalFilePath());
        if (!source.isEmpty() && !device.is<Solid::OpticalDrive>() && (!usbPartitionsOnly || registrationForSource(source).isEmpty())) {
            result.append({i18nc("@item storage device with its Linux device name", "%1 (%2)", device.description(), block->device()),
                           source,
                           device,
                           usbPartitionsOnly && m_operations.contains(unknownDeviceId(source))});
        }
    }
    return result;
}

QString RegisteredVolumes::unknownDeviceId(const QString &source)
{
    // Use the same mapping name for concurrent attempts on this device in separate windows.
    const QUuid namespaceId(QStringLiteral("bf962a21-64cf-43f2-b4ad-9dc0f7abe315"));
    return QUuid::createUuidV5(namespaceId, source).toString(QUuid::WithoutBraces);
}

void RegisteredVolumes::add(const QString &name, const QString &source, const QString &format)
{
    if (!registrationForSource(source).isEmpty() || m_discoveries.contains(unknownDeviceId(source))) {
        return;
    }
    saveRegistration({QUuid::createUuid().toString(QUuid::WithoutBraces), name, source, format, {}, false, false, Solid::Device()});
    Q_EMIT changed();
}

void RegisteredVolumes::remove(const QString &id)
{
    if (!volume(id).unlocked && !m_operations.contains(id)) {
        auto group = registrations().group(id);
        group.deleteGroup();
        group.sync();
        Q_EMIT changed();
    }
}

bool RegisteredVolumes::open(const QString &id, const QString &password)
{
    const auto item = volume(id);
    if (item.source.isEmpty() || (!item.sourceAvailable && !item.unlocked) || item.busy || m_disconnectedUnmounts.contains(id)) {
        return false;
    }
    m_operations.insert(id, item.unlocked ? Operation::Mount : Operation::UnlockAndMount);
    Q_EMIT changed();
    if (item.mountUrl.isLocalFile()) {
        finish(id, {}, item.mountUrl);
    } else if (item.unlocked) {
        mount(id);
    } else {
        EncryptedVolumeHelper::open(this, item.id, item.source, item.format, password, [this, id](const QString &error, const QString &detectedFormat) {
            if (!error.isEmpty()) {
                m_discoveries.remove(id);
                finish(id, error);
                return;
            }
            if (auto pending = m_discoveries.find(id); pending != m_discoveries.end()) {
                if (!knownTcryptFormat(detectedFormat)) {
                    closeMapping(id, i18nc("@info", "The encrypted-volume helper could not identify the volume format."));
                    return;
                }
                pending->format = detectedFormat;
            }
            mount(id);
        });
    }
    return true;
}

bool RegisteredVolumes::openUnknownDevice(const QString &source, const QString &password)
{
    const QString id = unknownDeviceId(source);
    if (password.isEmpty() || m_operations.contains(id) || volume(id).unlocked || m_disconnectedUnmounts.contains(id)) {
        return false;
    }
    const auto candidates = availableDevices(true);
    const auto candidate = std::find_if(candidates.cbegin(), candidates.cend(), [&source](const Candidate &device) {
        return device.source == source;
    });
    if (candidate == candidates.cend()) {
        return false;
    }
    m_discoveries.insert(id, {id, candidate->name, source, QStringLiteral("auto"), {}, false, false, candidate->sourceDevice});
    return open(id, password);
}

void RegisteredVolumes::mount(const QString &id, int attempts)
{
    const auto item = volume(id);
    if (TcryptDevices::isBlockSource(item.source) && (!item.sourceAvailable || (QFileInfo::exists(mappedDevice(id)) && !item.unlocked))) {
        unmountDisconnectedVolume(id);
        finish(id, i18nc("@info", "The encrypted device was disconnected."));
        return;
    }
    const auto device = deviceForPath(QFileInfo(mappedDevice(id)).canonicalFilePath());
    if (!device.is<Solid::StorageAccess>()) {
        if (attempts > 0) {
            QTimer::singleShot(250, this, [this, id, attempts] {
                mount(id, attempts - 1);
            });
        } else {
            const QString error = i18nc("@info", "The unlocked volume did not provide a mountable filesystem.");
            if (m_operations.value(id) == Operation::UnlockAndMount) {
                closeMapping(id, error);
            } else {
                finish(id, error);
            }
        }
        return;
    }
    const auto call = filesystemCall(device.udi(), QStringLiteral("Mount"));
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, id, watcher] {
        const QDBusPendingReply<QString> reply = *watcher;
        watcher->deleteLater();
        const auto item = volume(id);
        if (TcryptDevices::isBlockSource(item.source) && !item.unlocked) {
            unmountDisconnectedVolume(id, reply.isError() ? QString() : reply.value());
            finish(id, i18nc("@info", "The encrypted device was disconnected."));
        } else if (!reply.isError()) {
            finish(id, {}, QUrl::fromLocalFile(reply.value()));
        } else {
            if (item.mountUrl.isLocalFile()) {
                finish(id, {}, item.mountUrl);
            } else if (m_operations.value(id) == Operation::UnlockAndMount) {
                closeMapping(id, reply.error().message());
            } else {
                finish(id, reply.error().message());
            }
        }
    });
}

void RegisteredVolumes::lock(const QString &id)
{
    const auto item = volume(id);
    if (!item.unlocked || item.busy) {
        return;
    }
    m_operations.insert(id, Operation::Lock);
    Q_EMIT changed();
    if (!item.mountUrl.isLocalFile()) {
        closeMapping(id);
        return;
    }
    const auto device = deviceForPath(QFileInfo(mappedDevice(id)).canonicalFilePath());
    const auto call = filesystemCall(device.udi(), QStringLiteral("Unmount"));
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, id, watcher] {
        const QDBusPendingReply<> reply = *watcher;
        watcher->deleteLater();
        if (reply.isError()) {
            finish(id, reply.error().message());
        } else {
            closeMapping(id);
        }
    });
}

void RegisteredVolumes::closeMapping(const QString &id, const QString &mountError)
{
    EncryptedVolumeHelper::close(this, id, [this, id, mountError](const QString &error, const QString &) {
        finish(id, mountError.isEmpty() ? error : mountError + (error.isEmpty() ? QString() : QLatin1Char('\n') + error));
    });
}

void RegisteredVolumes::finish(const QString &id, const QString &error, const QUrl &url)
{
    if (auto pending = m_discoveries.find(id); pending != m_discoveries.end()) {
        if (error.isEmpty() && url.isLocalFile() && knownTcryptFormat(pending->format)) {
            saveRegistration(pending.value());
            m_discoveries.erase(pending);
        } else if (!QFileInfo::exists(mappedDevice(id))) {
            m_discoveries.erase(pending);
        }
    }
    m_operations.remove(id);
    Q_EMIT changed();
    if (!error.isEmpty()) {
        Q_EMIT failed(id, error);
    } else if (url.isLocalFile()) {
        Q_EMIT opened(id, url);
    }
}
