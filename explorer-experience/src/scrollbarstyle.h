// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "explorerexperienceplugin.h"

namespace ExplorerExperience
{
QStyle *createScrollBarStyle(QStyle *baseStyle, WinixExplorer::ExplorerExperiencePlugin::ScrollBarTarget target);
}
