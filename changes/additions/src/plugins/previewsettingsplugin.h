// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QIcon>
#include <QtPlugin>
#include <functional>

class QWidget;

namespace WinixExplorer
{
// Optional extension: keeps the PreviewPanel/1.0 interface compatible with hosts
// and plugins that only support the standalone preview settings dialog.
class PreviewSettingsPlugin
{
public:
    virtual ~PreviewSettingsPlugin() = default;
    virtual QWidget *createSettingsWidget(QWidget *parent, std::function<void()> changed) = 0;
    virtual QIcon settingsIcon() const = 0;
    virtual bool applySettings(QWidget *widget) = 0;
    virtual void restoreDefaults(QWidget *widget) = 0;
    virtual void setSettingsHandler(QWidget *preview, std::function<void()> handler) = 0;
};
}

#define WINIXEXPLORER_PREVIEW_SETTINGS_IID "org.winix.PreviewSettings/1.0"
Q_DECLARE_INTERFACE(WinixExplorer::PreviewSettingsPlugin, WINIXEXPLORER_PREVIEW_SETTINGS_IID)
