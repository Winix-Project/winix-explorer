// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QApplication>
#include <QMenu>
#include <QObject>
#include <QtPlugin>

class QApplication;

namespace WinixExplorer
{
class ContextMenuPlugin
{
public:
    virtual ~ContextMenuPlugin() = default;
    virtual void install(QApplication &application, bool inferWidgetMenus) = 0;
    virtual QAction *exec(QMenu &menu, const QPoint &position) = 0;
};

namespace ContextMenu
{
inline constexpr auto surfaceProperty = "winixexplorerXplorerContextMenu";
inline constexpr auto instanceProperty = "winixexplorerXplorerContextMenuInstance";
inline constexpr auto enabledProperty = "winixexplorerXplorerContextMenuEnabled";
inline constexpr auto nextMenuProperty = "winixexplorerXplorerNextContextMenu";
inline constexpr auto variantProperty = "winixexplorerXplorerContextVariant";
inline constexpr auto commandProperty = "winixexplorerXplorerContextCommand";
inline constexpr auto newFileMenuProperty = "winixexplorerXplorerContextNewFileMenu";
inline constexpr auto openWithApplicationProperty = "winixexplorerXplorerOpenWithApplication";

inline bool isOpenWithApplication(const QAction &action)
{
    // KIO also uses the openwith name for the generic chooser when there are no offers.
    return (action.objectName() == QLatin1String("openwith") && action.data().isValid())
        || action.property(openWithApplicationProperty).toBool();
}

inline QAction *exec(QMenu &menu, const QPoint &position)
{
    const auto address = qApp->property(instanceProperty).value<quintptr>();
    auto *plugin = reinterpret_cast<ContextMenuPlugin *>(address);
    return plugin ? plugin->exec(menu, position) : menu.exec(position);
}

inline void mark(QMenu &menu, const char *surface, const char *variant = nullptr)
{
    menu.setProperty(surfaceProperty, QString::fromLatin1(surface));
    if (variant) {
        menu.setProperty(variantProperty, QString::fromLatin1(variant));
    }
}

inline void mark(QAction *action, const char *command)
{
    action->setProperty(commandProperty, QString::fromLatin1(command));
}
}
}

#define WINIXEXPLORER_CONTEXT_MENU_IID "org.winix.ContextMenu/1.0"
Q_DECLARE_INTERFACE(WinixExplorer::ContextMenuPlugin, WINIXEXPLORER_CONTEXT_MENU_IID)
