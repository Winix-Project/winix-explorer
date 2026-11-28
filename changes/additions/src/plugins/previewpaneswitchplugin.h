// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QtPlugin>

class QAction;
class QWidget;

namespace WinixExplorer
{
// Optional host controls; the original PreviewPanel/1.0 interface stays compatible.
class PreviewPaneSwitchPlugin
{
public:
    virtual ~PreviewPaneSwitchPlugin() = default;
    virtual void setPaneSwitchAction(QWidget *preview, QAction *action) = 0;
};
}

#define WINIXEXPLORER_PREVIEW_PANE_SWITCH_IID "org.winix.PreviewPaneSwitch/1.0"
Q_DECLARE_INTERFACE(WinixExplorer::PreviewPaneSwitchPlugin, WINIXEXPLORER_PREVIEW_PANE_SWITCH_IID)
