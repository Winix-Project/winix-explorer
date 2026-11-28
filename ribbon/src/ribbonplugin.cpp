// SPDX-License-Identifier: GPL-2.0-or-later

#include "plugins/ribbonplugin.h"
#include "ribbonwindow.h"

#include <KXmlGuiWindow>
#include <utility>

class RibbonPlugin final : public QObject, public WinixExplorer::RibbonPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID WINIXEXPLORER_RIBBON_IID FILE "ribbon.json")
    Q_INTERFACES(WinixExplorer::RibbonPlugin)

public:
    void install(KXmlGuiWindow &window,
                 std::function<WinixExplorer::RibbonContext()> context,
                 std::function<void(const QString &)> submitSearch) override
    {
        new RibbonWindow(window, std::move(context), std::move(submitSearch));
    }
};

#include "ribbonplugin.moc"
