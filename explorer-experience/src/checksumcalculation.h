// SPDX-License-Identifier: LGPL-2.0-or-later
#pragma once
#include <QCryptographicHash>
#include <QPromise>
#include <QString>

namespace ExplorerExperience
{
void calculateChecksum(QPromise<QByteArray> &promise, const QString &path, QCryptographicHash::Algorithm algorithm);
}
