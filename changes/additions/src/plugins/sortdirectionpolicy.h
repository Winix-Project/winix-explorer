// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QByteArrayView>

namespace WinixExplorer::SortDirection
{
inline constexpr auto descendingFirstProperty = "winixexplorerSortDescendingFirst";

inline bool isDateRole(QByteArrayView role)
{
    return role == "modificationtime" || role == "creationtime" || role == "accesstime"
        || role == "deletiontime" || role == "imageDateTime";
}

inline bool descendingFirst(QByteArrayView role)
{
    return role == "size" || isDateRole(role);
}
}
