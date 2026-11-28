// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QString>
#include <QUuid>
#include <QUrl>

namespace WinixExplorer::RegisteredVolumeUrl
{
inline QString id(const QUrl &url)
{
    if (url.scheme() != QLatin1String("thispc") || !url.authority().isEmpty() || url.hasQuery() || url.hasFragment()) {
        return {};
    }
    const auto path = url.path();
    const auto prefix = QStringLiteral("/volumes/");
    if (!path.startsWith(prefix)) {
        return {};
    }
    const auto value = path.sliced(prefix.size());
    const QUuid uuid(value);
    return !uuid.isNull() && uuid.toString(QUuid::WithoutBraces) == value ? value : QString();
}

inline QUrl url(const QString &id)
{
    const QUrl result(QStringLiteral("thispc:/volumes/") + id);
    return RegisteredVolumeUrl::id(result) == id && !id.isEmpty() ? result : QUrl();
}
}
