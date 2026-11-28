/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef SIDEBARICONS_H
#define SIDEBARICONS_H

#include "winixexplorer_export.h"

#include <QIcon>
#include <QStringList>

namespace SidebarIcons
{
WINIXEXPLORER_EXPORT QIcon icon(const QString &name, const QString &fallback = QStringLiteral("unknown"));
WINIXEXPLORER_EXPORT QIcon withEmblems(const QIcon &base, const QStringList &names);
}

#endif
