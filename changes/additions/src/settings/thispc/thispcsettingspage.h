// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "settings/settingspagebase.h"

class QCheckBox;
class QLineEdit;
class KIconButton;

class ThisPcSettingsPage : public SettingsPageBase
{
    Q_OBJECT

public:
    explicit ThisPcSettingsPage(QWidget *parent = nullptr);
    void applySettings() override;
    void restoreDefaults() override;

private:
    void loadSettings();
    void setDraftIcon(const QString &source);
    void restoreAppearanceDefaults();
    QLineEdit *m_name;
    KIconButton *m_icon;
    QString m_iconSource;
    QCheckBox *m_showThisPc;
    QCheckBox *m_showRoot;
};
