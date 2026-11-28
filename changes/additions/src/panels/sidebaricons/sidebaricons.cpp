/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "sidebaricons.h"

#include <KIconUtils>
#include <QDir>
#include <QHash>

QIcon SidebarIcons::icon(const QString &name, const QString &fallback)
{
    static const auto icons = [] {
        const QDir directory(QStringLiteral(":/winixexplorer/sidebar"));
        QHash<QString, QIcon> result;
        for (const QString &file : directory.entryList({QStringLiteral("*.svg")}, QDir::Files)) {
            result.insert(file.chopped(4), QIcon(directory.filePath(file)));
        }
        return result;
    }();

    // Native bookmarks can carry absolute paths, including snapshotted drive artwork.
    if (QDir::isAbsolutePath(name)) {
        const QIcon custom(name);
        if (!custom.isNull()) {
            return custom;
        }
    }

    // Named icons use the bundled resource collection.
    const auto found = icons.constFind(name);
    if (found != icons.cend()) {
        return found.value();
    }
    return icons.value(fallback, icons.value(QStringLiteral("unknown")));
}

QIcon SidebarIcons::withEmblems(const QIcon &base, const QStringList &names)
{
    if (names.isEmpty()) {
        return base;
    }

    // Use the same placement order as KIconUtils' icon-name overload.
    static constexpr Qt::Corner corners[] = {
        Qt::BottomRightCorner, Qt::BottomLeftCorner, Qt::TopLeftCorner, Qt::TopRightCorner,
    };
    QHash<Qt::Corner, QIcon> emblems;
    for (qsizetype i = 0; i < names.size() && i < 4; ++i) {
        if (!names[i].isEmpty()) {
            emblems.insert(corners[i], icon(names[i]));
        }
    }
    return KIconUtils::addOverlays(base, emblems);
}
