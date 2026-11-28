// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "winixexplorer_export.h"

#include <QString>

class QMainWindow;

namespace WinixExplorer
{
class DetailsPaneChecksums;
class DetailsPaneStyle;
class ExplorerExperiencePlugin;
class ExperienceSettingsPlugin;

namespace ExplorerExperience
{
WINIXEXPLORER_EXPORT const ExplorerExperiencePlugin *plugin();
WINIXEXPLORER_EXPORT const ExperienceSettingsPlugin *settingsPlugin();
WINIXEXPLORER_EXPORT const DetailsPaneStyle *detailsPaneStyle();
WINIXEXPLORER_EXPORT const DetailsPaneChecksums *detailsPaneChecksums();
WINIXEXPLORER_EXPORT const QString &defaultFolderIconPath();
WINIXEXPLORER_EXPORT bool usesWindowStatusBar();
WINIXEXPLORER_EXPORT void installWindowTitleBar(QMainWindow *window);
WINIXEXPLORER_EXPORT bool allowsSelectionMode();
WINIXEXPLORER_EXPORT bool usesAltDoubleClickForProperties();
WINIXEXPLORER_EXPORT bool usesInlineNewItemNaming();
WINIXEXPLORER_EXPORT bool usesFullIconSelection();
}
}
