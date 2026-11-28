/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef DRIVEENCRYPTIONSTATE_H
#define DRIVEENCRYPTIONSTATE_H

#include <QDBusObjectPath>
#include <Solid/Device>
#include <Solid/GenericInterface>
#include <Solid/StorageAccess>
#include <Solid/StorageVolume>

namespace DriveEncryption
{
enum class State { Unencrypted, Locked, Unlocked };

inline const auto cleartextDeviceProperty = QStringLiteral("CleartextDevice");
inline const auto versionProperty = QStringLiteral("IdVersion");

inline QString cleartextDevicePath(const Solid::GenericInterface *generic)
{
    return generic ? generic->property(cleartextDeviceProperty).value<QDBusObjectPath>().path() : QString();
}

inline State state(const Solid::Device &device)
{
    const auto *access = device.as<Solid::StorageAccess>();
    if (!access) {
        return State::Unencrypted;
    }
    if (const auto *volume = device.as<Solid::StorageVolume>(); volume && volume->encryptedContainer().isValid()) {
        return State::Unlocked;
    }
    if (!access->isEncrypted()) {
        return State::Unencrypted;
    }

    // UDisks2 exposes the cleartext device as soon as the container is unlocked.
    const QString cleartext = cleartextDevicePath(device.as<Solid::GenericInterface>());
    const bool unlocked = access->isAccessible() || (!cleartext.isEmpty() && cleartext != QLatin1String("/"));
    return unlocked ? State::Unlocked : State::Locked;
}
}

#endif
