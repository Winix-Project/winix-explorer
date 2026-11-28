// SPDX-License-Identifier: GPL-2.0-or-later

#include "thispcstorageactions.h"
#include "thispcentries.h"
#include "storage/registeredvolumes.h"

#include <KLocalizedString>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QPointer>
#include <QTimer>
#include <Solid/StorageAccess>

#include <utility>

namespace ThisPc
{
namespace
{
QSet<QString> placeDeviceIds(const KFilePlacesModel *places)
{
    QSet<QString> ids;
    for (int row = 0; row < places->rowCount(); ++row) {
        const QModelIndex index = places->index(row, 0);
        if (isDeviceGroup(places->groupType(index))) {
            ids.insert(places->deviceForIndex(index).udi());
        }
    }
    return ids;
}
}

StorageActions::StorageActions(KFilePlacesModel *places, WinixExplorer::LocationPage::PlacesModelFactory factory,
                               NetworkLocations &network, RegisteredVolumes &registered, QObject *parent)
    : QObject(parent)
    , m_places(places)
    , m_createPlacesModel(factory)
    , m_network(network)
    , m_registered(registered)
{
    connect(&m_registered, &RegisteredVolumes::changed, this, &StorageActions::devicesChanged);
    connect(&m_registered, &RegisteredVolumes::opened, this, [this](const QString &id, const QUrl &url) {
        if (id == m_pendingRegisteredVolume) {
            m_pendingRegisteredVolume.clear();
            Q_EMIT openRequested(url, m_pendingRegisteredTarget);
        }
    });
    connect(&m_registered, &RegisteredVolumes::failed, this, [this](const QString &id, const QString &error) {
        const bool initiatedHere = id == m_pendingRegisteredVolume;
        if (initiatedHere) {
            m_pendingRegisteredVolume.clear();
        }
        Q_EMIT errorMessage(error, initiatedHere);
    });
    if (m_places) {
        connectPlacesModel();
        if (m_createPlacesModel) {
            QDBusConnection::systemBus().connect(QStringLiteral("org.freedesktop.UDisks2"),
                                                 QStringLiteral("/org/freedesktop/UDisks2"),
                                                 QStringLiteral("org.freedesktop.DBus.ObjectManager"),
                                                 QStringLiteral("InterfacesAdded"),
                                                 this,
                                                 SLOT(storageInterfacesAdded(QDBusMessage)));
        }
    }
}

KFilePlacesModel *StorageActions::places() const
{
    return m_places;
}

void StorageActions::requestRescan()
{
    if (m_places && m_createPlacesModel) {
        m_checkEncryptedDevices = true;
        Q_EMIT devicesChanged();
    }
}

void StorageActions::refreshDevices()
{
    const QPointer<StorageActions> self(this);
    // Some backends report accessibility without a separate mount-completion signal.
    if (m_pendingDevice.isValid() && m_places->deviceAccessibility(m_pendingDevice) == KFilePlacesModel::Accessible) {
        finishMount(true);
    }
    if (self) {
        rescanEncryptedDevices();
    }
}

void StorageActions::abandonNavigation()
{
    m_pendingDevice = QPersistentModelIndex();
    m_pendingRegisteredVolume.clear();
    ++m_navigationGeneration;
}

void StorageActions::openDevice(const QPersistentModelIndex &device, OpenTarget target)
{
    if (!device.isValid() || device.model() != m_places) {
        return;
    }
    const auto *access = m_places->deviceForIndex(device).as<Solid::StorageAccess>();
    if (!access) {
        return;
    }
    const auto state = m_places->deviceAccessibility(device);
    if (state == KFilePlacesModel::TeardownInProgress) {
        return;
    }
    if (state != KFilePlacesModel::SetupInProgress && access->isAccessible()) {
        const QUrl url = m_places->url(device);
        if (url.isLocalFile()) {
            Q_EMIT openRequested(url, target);
        }
        return;
    }
    m_pendingDevice = device;
    m_pendingTarget = target;
    if (state != KFilePlacesModel::SetupInProgress) {
        m_places->requestSetup(device);
    }
}

bool StorageActions::canOpenEncrypted(const QString &id, bool unknown) const
{
    return m_pendingRegisteredVolume.isEmpty() && (unknown || !m_registered.volume(id).busy);
}

void StorageActions::openEncrypted(const QString &id, bool unknown, const QString &password, OpenTarget target)
{
    if (!canOpenEncrypted(id, unknown) || (unknown && password.isEmpty())) {
        return;
    }
    m_pendingRegisteredVolume = unknown ? RegisteredVolumes::unknownDeviceId(id) : id;
    m_pendingRegisteredTarget = target;
    const bool started = unknown ? m_registered.openUnknownDevice(id, password) : m_registered.open(id, password);
    if (!started) {
        m_pendingRegisteredVolume.clear();
        if (unknown) {
            Q_EMIT errorMessage(i18nc("@info", "The partition is no longer available to unlock."), true);
        }
    }
}

void StorageActions::openNetworkDrive(const QString &id, OpenTarget target)
{
    const auto drive = m_network.drive(id);
    if (m_network.state(drive) == NetworkLocations::State::Mounted) {
        Q_EMIT openRequested(QUrl::fromLocalFile(drive.path), target);
    } else if (const auto action = m_network.connectAction(drive); action != NetworkLocations::Action::None) {
        operateNetworkDrive(id, action, target);
    }
}

void StorageActions::operateNetworkDrive(const QString &id, NetworkLocations::Action action, std::optional<OpenTarget> target)
{
    const auto generation = m_navigationGeneration;
    m_network.operate(id, action, this, [this, id, target, generation](const QString &error) {
        if (!error.isEmpty()) {
            Q_EMIT errorMessage(error, true);
            return;
        }
        if (target && generation == m_navigationGeneration) {
            const auto drive = m_network.drive(id);
            if (m_network.state(drive) == NetworkLocations::State::Mounted) {
                Q_EMIT openRequested(QUrl::fromLocalFile(drive.path), *target);
            }
        }
    });
}

void StorageActions::connectPlacesModel()
{
    if (m_places->QObject::parent() == this) {
        connect(m_places, &KFilePlacesModel::errorMessage, this, [this](const QString &message) {
            Q_EMIT errorMessage(message, true);
        });
    }
    connect(m_places, &QAbstractItemModel::rowsInserted, this, &StorageActions::devicesChanged);
    connect(m_places, &QAbstractItemModel::rowsRemoved, this, &StorageActions::devicesChanged);
    connect(m_places, &QAbstractItemModel::modelReset, this, &StorageActions::devicesChanged);
    connect(m_places, &KFilePlacesModel::reloaded, this, &StorageActions::devicesChanged);
    connect(m_places, &QAbstractItemModel::dataChanged, this, [this](const QModelIndex &first, const QModelIndex &last) {
        for (int row = first.row(); row <= last.row(); ++row) {
            if (isDeviceGroup(m_places->groupType(m_places->index(row, 0)))) {
                Q_EMIT devicesChanged();
                return;
            }
        }
    });
    connect(m_places, &KFilePlacesModel::setupDone, this, [this](const QModelIndex &device, bool success) {
        if (m_pendingDevice.isValid() && device == m_pendingDevice) {
            finishMount(success);
        }
    });
}

void StorageActions::storageInterfacesAdded(const QDBusMessage &message)
{
    const auto interfaces = qdbus_cast<QMap<QString, QVariantMap>>(message.arguments().value(1));
    if (interfaces.contains(QStringLiteral("org.freedesktop.UDisks2.Encrypted"))) {
        requestRescan();
    }
}

void StorageActions::rescanEncryptedDevices()
{
    if (!m_checkEncryptedDevices || !m_places || !m_createPlacesModel || m_pendingDevice.isValid() || m_replacementPlaces) {
        return;
    }
    m_checkEncryptedDevices = false;

    // Solid can drop a volume when its old signature is removed without announcing it as
    // a new Places device when the encrypted interface returns on the same block object.
    const auto existing = placeDeviceIds(m_places);
    QSet<QString> missing;
    const auto encrypted = Solid::Device::listFromQuery(QStringLiteral("[ StorageVolume.ignored == false AND StorageVolume.usage == 'Encrypted' ]"));
    for (const auto &device : encrypted) {
        if (!existing.contains(device.udi())) {
            missing.insert(device.udi());
        }
    }
    if (missing.isEmpty()) {
        return;
    }

    auto *replacement = m_createPlacesModel(this);
    m_replacementPlaces = replacement;
    connect(replacement, &KFilePlacesModel::reloaded, this, [this, replacement, missing] {
        const auto recovered = placeDeviceIds(replacement) - placeDeviceIds(m_places);
        if (!recovered.intersects(missing)) {
            return;
        }
        m_replacementPlaces = nullptr;
        replacement->disconnect(this);
        if (m_pendingDevice.isValid()) {
            m_checkEncryptedDevices = true;
            replacement->deleteLater();
            return;
        }
        auto *previous = std::exchange(m_places, replacement);
        previous->disconnect(this);
        if (previous->QObject::parent() == this) {
            previous->deleteLater();
        }
        connectPlacesModel();
        Q_EMIT devicesChanged();
    });
    QTimer::singleShot(1000, replacement, [this, replacement] {
        if (m_replacementPlaces == replacement) {
            m_replacementPlaces = nullptr;
            replacement->deleteLater();
            if (m_checkEncryptedDevices) {
                Q_EMIT devicesChanged();
            }
        }
    });
}

void StorageActions::finishMount(bool success)
{
    const QPointer<StorageActions> self(this);
    const auto device = std::exchange(m_pendingDevice, QPersistentModelIndex());
    const QUrl target = m_places->url(device);
    if (success && target.isLocalFile()) {
        Q_EMIT openRequested(target, m_pendingTarget);
    } else {
        Q_EMIT errorMessage(i18nc("@info", "Could not open %1.", m_places->text(device)), true);
    }
    if (self && m_checkEncryptedDevices) {
        Q_EMIT devicesChanged();
    }
}
}
