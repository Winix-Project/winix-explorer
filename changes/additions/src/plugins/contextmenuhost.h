// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "contextmenuplugin.h"

#include <KPluginMetaData>
#include <QApplication>
#include <QPluginLoader>

namespace WinixExplorer::ContextMenu
{
inline void install(QApplication &application, bool inferWidgetMenus = true)
{
    static auto *const instance = [] {
        const auto metadata = KPluginMetaData::findPluginById(QStringLiteral("winixexplorer"), QStringLiteral("context-menu"));
        if (!metadata.isValid()) {
            return static_cast<ContextMenuPlugin *>(nullptr);
        }
        QPluginLoader loader(metadata.fileName());
        auto *plugin = qobject_cast<ContextMenuPlugin *>(loader.instance());
        if (!plugin) {
            qWarning() << "Could not load the Winix Explorer Context Menu plugin:" << loader.errorString();
        }
        return plugin;
    }();
    if (instance) {
        instance->install(application, inferWidgetMenus);
        application.setProperty(instanceProperty, QVariant::fromValue(reinterpret_cast<quintptr>(instance)));
    }
}
}
