// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QString>

#include <functional>

class QObject;

namespace EncryptedVolumeHelper
{
using Completion = std::function<void(const QString &error, const QString &detectedFormat)>;

void open(QObject *owner, const QString &id, const QString &source, const QString &format, const QString &password, Completion done);
void close(QObject *owner, const QString &id, Completion done);
}
