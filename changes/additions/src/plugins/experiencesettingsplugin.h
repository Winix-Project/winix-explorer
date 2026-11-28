// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QIcon>
#include <QtPlugin>
#include <functional>

class QWidget;

namespace WinixExplorer
{
class ExperienceSettingsPlugin
{
public:
    virtual ~ExperienceSettingsPlugin() = default;
    virtual QWidget *createSettingsWidget(QWidget *parent, std::function<void()> changed) const = 0;
    virtual QIcon settingsIcon() const = 0;
    virtual bool applySettings(QWidget *widget) const = 0;
    virtual void restoreDefaults(QWidget *widget) const = 0;
};
}

Q_DECLARE_INTERFACE(WinixExplorer::ExperienceSettingsPlugin, "org.winix.ExperienceSettings/1.0")
