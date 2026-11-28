// SPDX-License-Identifier: GPL-2.0-or-later
#include "applicationui.h"
#include "contextmenuhost.h"
#include "explorerexperiencehost.h"
#include "explorerexperienceplugin.h"
#include "panels/places/placespanel.h"
#include "winixexplorerviewcontainer.h"

#if __has_include(<KStyleManager>)
#include <KStyleManager>
#endif

namespace
{
bool isMainViewScrollBar(const QWidget *widget)
{
    for (auto *parent = widget ? widget->parentWidget() : nullptr; parent && !parent->isWindow(); parent = parent->parentWidget()) {
        if (qobject_cast<const PlacesPanel *>(parent) || qobject_cast<const WinixExplorerViewContainer *>(parent)
            || parent->objectName() == QLatin1String("winixPreviewDock")) {
            return true;
        }
    }
    return false;
}
}

void WinixExplorer::initializeApplicationUi(QApplication &application)
{
#if __has_include(<KStyleManager>)
    KStyleManager::initStyle();
#elif defined(Q_OS_MACOS) || defined(Q_OS_WIN)
    QApplication::setStyle(QStringLiteral("breeze"));
#endif
    if (const auto *experience = ExplorerExperience::plugin()) {
        if (auto *style = experience->createScrollBarStyle(application.style(), isMainViewScrollBar)) {
            QApplication::setStyle(style);
        }
    }
    ContextMenu::install(application);
}
