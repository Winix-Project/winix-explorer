// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "driveletters.h"

#include <Solid/Device>

class NetworkLocations;
class RegisteredVolumes;

namespace DriveLetterDevices
{
inline const auto systemId = QStringLiteral("system");
inline const auto homeKey = QStringLiteral("home");

struct Inventory {
    QHash<QString, DriveLetters::Label> labels;
    QHash<QString, QString> names;
    QList<DriveLetters::Volume> volumes;
    QStringList mountIds;
    QList<Solid::Device> systemDevices;
};

Inventory discover(const KFilePlacesModel &places, const RegisteredVolumes &registered, const NetworkLocations &networkLocations);
}
