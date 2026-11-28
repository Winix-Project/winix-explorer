// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QList>
#include <QStringList>
#include <KFileItem>
#include <QUrl>
#include <QtPlugin>

#include <functional>

class KXmlGuiWindow;
class QAction;
class QWidgetAction;

namespace WinixExplorer
{
struct RibbonContext {
    QUrl location;
    QString searchText;
    QString locationName;
    QStringList selectedMimeTypes;
    KFileItemList selection;
    QWidgetAction *searchTools = nullptr;
    bool shortcutSelected = false;
    bool applicationSelected = false;
    bool drive = false;
    QList<QAction *> locationActions;
};

class RibbonPlugin
{
public:
    virtual ~RibbonPlugin() = default;

    // The host owns all file operations and the active view. The plugin presents its actions.
    virtual void install(KXmlGuiWindow &window,
                         std::function<RibbonContext()> context,
                         std::function<void(const QString &)> submitSearch) = 0;
};
}

#define WINIXEXPLORER_RIBBON_IID "org.winix.Ribbon/3.0"
Q_DECLARE_INTERFACE(WinixExplorer::RibbonPlugin, WINIXEXPLORER_RIBBON_IID)
