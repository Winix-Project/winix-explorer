// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;

namespace ExplorerExperience
{
bool selectionModeDisabled();
bool autoNameSameFolderCopies();
bool altDoubleClickPropertiesEnabled();
bool fullIconSelectionEnabled();
bool createItemsWithoutNamingDialog();

class SettingsPage final : public QWidget
{
    Q_OBJECT
public:
    explicit SettingsPage(QWidget *parent);
    bool applySettings();
    void restoreDefaults();

Q_SIGNALS:
    void changed();

private:
    QComboBox *m_colorMode;
    QString m_savedColorMode;
    QCheckBox *m_disableSelectionMode;
    QCheckBox *m_altDoubleClickProperties;
    QCheckBox *m_fullIconSelection;
    QCheckBox *m_underlineActiveFolderTab;
    QCheckBox *m_windowsTitleBar;
    QCheckBox *m_autoNameSameFolderCopies;
    QCheckBox *m_createItemsWithoutNamingDialog;
    QLabel *m_error;
    bool m_savedDisabled;
    bool m_savedAutoNameSameFolderCopies;
    bool m_savedAltDoubleClickProperties;
    bool m_savedFullIconSelection;
    bool m_savedUnderlineActiveFolderTab;
    bool m_savedWindowsTitleBar;
    bool m_savedCreateItemsWithoutNamingDialog;
};
}
