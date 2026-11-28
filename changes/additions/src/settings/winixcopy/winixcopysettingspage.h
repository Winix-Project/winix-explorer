// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QWidget>
#include <QJsonObject>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QSpinBox;

class WinixCopySettingsPage final : public QWidget
{
    Q_OBJECT

public:
    explicit WinixCopySettingsPage(QWidget *parent = nullptr);
    bool applySettings();
    void restoreDefaults();

Q_SIGNALS:
    void changed();

private:
    static QString executable();
    QCheckBox *m_autoClose;
    QCheckBox *m_windowsTitleBar;
    bool m_initialWindowsTitleBar = true;
    bool m_initialAutoClose = true;
    bool m_windowDirty = false;
    QJsonObject logPreferences() const;
    QCheckBox *m_logsEnabled;
    QCheckBox *m_autoDelete;
    QLineEdit *m_logDirectory;
    QSpinBox *m_retentionValue;
    QComboBox *m_retentionUnit;
    QJsonObject m_initialLogs;
    bool m_logsDirty = false;
    QCheckBox *m_enabled;
    QLabel *m_error;
    bool m_initialEnabled;
    bool m_dirty = false;
};
