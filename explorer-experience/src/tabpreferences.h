// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <KConfigGroup>
#include <KSharedConfig>

namespace ExplorerExperience
{
inline KSharedConfig::Ptr tabPreferences()
{
    return KSharedConfig::openConfig(QStringLiteral("winixexplorerrc"));
}

inline bool underlineActiveFolderTab()
{
    return KConfigGroup(tabPreferences(), QStringLiteral("ExplorerExperience")).readEntry("UnderlineActiveFolderTab", true);
}
}
