// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <Solid/Device>
#include <Solid/StorageDrive>

namespace StorageDevice
{
inline bool isRemovable(Solid::Device device)
{
    for (; device.isValid(); device = device.parent()) {
        if (const auto *drive = device.as<Solid::StorageDrive>()) {
            return drive->isRemovable() || drive->isHotpluggable();
        }
    }
    return false;
}
}
