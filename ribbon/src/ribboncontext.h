// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "plugins/ribbonplugin.h"

namespace Ribbon
{
struct ContextTab {
    QString id;
    QString title;
    bool enabled = true;
};

QList<ContextTab> allContextTabs();
QString contextToolbarName(const QString &id);
QList<ContextTab> contextualTabs(const WinixExplorer::RibbonContext &state);
}
