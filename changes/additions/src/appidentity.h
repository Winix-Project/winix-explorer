/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef WINIXEXPLORER_APPIDENTITY_H
#define WINIXEXPLORER_APPIDENTITY_H

#include <QString>

namespace WinixExplorer::AppIdentity
{
inline const QString name = QStringLiteral("winixexplorer");
inline const QString desktopName = QStringLiteral("org.winix.Explorer");
inline const QString organizationDomain = QStringLiteral("winix.org");
inline const QString configFile = name + QStringLiteral("rc");
inline const QString dbusService = QStringLiteral("org.winix.") + name;
inline const QString mainWindowPath = QLatin1Char('/') + QString(name).replace(QLatin1Char('-'), QLatin1Char('_')) + QStringLiteral("/WinixExplorer_1");
}

#endif
