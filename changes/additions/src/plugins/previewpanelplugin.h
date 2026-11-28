// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QtPlugin>

class QString;
class QUrl;
class QWidget;

namespace WinixExplorer
{
class PreviewPanelPlugin
{
public:
    virtual ~PreviewPanelPlugin() = default;
    virtual QWidget *createWidget(QWidget *parent) = 0;

    // An empty URL clears the preview. The widget was created by this plugin.
    virtual void setSelection(QWidget *widget, const QUrl &url, const QString &mimeType) = 0;
};
}

#define WINIXEXPLORER_PREVIEW_PANEL_IID "org.winix.PreviewPanel/1.0"
Q_DECLARE_INTERFACE(WinixExplorer::PreviewPanelPlugin, WINIXEXPLORER_PREVIEW_PANEL_IID)
