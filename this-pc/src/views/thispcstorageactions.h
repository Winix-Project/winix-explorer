// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "plugins/thispcplugin.h"
#include "storage/networklocations.h"

#include <QPersistentModelIndex>

#include <optional>

class QDBusMessage;
class RegisteredVolumes;

namespace ThisPc
{
class StorageActions final : public QObject
{
    Q_OBJECT

public:
    using OpenTarget = WinixExplorer::LocationPage::OpenTarget;

    StorageActions(KFilePlacesModel *places, WinixExplorer::LocationPage::PlacesModelFactory factory,
                   NetworkLocations &network, RegisteredVolumes &registered, QObject *parent);

    KFilePlacesModel *places() const;
    void requestRescan();
    void refreshDevices();
    void abandonNavigation();

    void openDevice(const QPersistentModelIndex &device, OpenTarget target);
    bool canOpenEncrypted(const QString &id, bool unknown) const;
    void openEncrypted(const QString &id, bool unknown, const QString &password, OpenTarget target);
    void openNetworkDrive(const QString &id, OpenTarget target);
    void operateNetworkDrive(const QString &id, NetworkLocations::Action action, std::optional<OpenTarget> target = {});

Q_SIGNALS:
    void devicesChanged();
    void openRequested(const QUrl &url, OpenTarget target);
    void errorMessage(const QString &message, bool initiatedHere);

private Q_SLOTS:
    void storageInterfacesAdded(const QDBusMessage &message);

private:
    void connectPlacesModel();
    void rescanEncryptedDevices();
    void finishMount(bool success);

    KFilePlacesModel *m_places;
    const WinixExplorer::LocationPage::PlacesModelFactory m_createPlacesModel;
    NetworkLocations &m_network;
    RegisteredVolumes &m_registered;
    KFilePlacesModel *m_replacementPlaces = nullptr;
    bool m_checkEncryptedDevices = false;
    QPersistentModelIndex m_pendingDevice;
    OpenTarget m_pendingTarget = OpenTarget::CurrentTab;
    QString m_pendingRegisteredVolume;
    OpenTarget m_pendingRegisteredTarget = OpenTarget::CurrentTab;
    quint64 m_navigationGeneration = 0;
};
}
