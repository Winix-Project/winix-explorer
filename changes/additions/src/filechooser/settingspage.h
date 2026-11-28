// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QWidget>
class QCheckBox;
class QLabel;
class QJsonObject;

class FileChooserSettingsPage final : public QWidget
{
    Q_OBJECT
public:
    explicit FileChooserSettingsPage(QWidget *parent = nullptr, bool embedded = false);
    bool applySettings();
    void restoreDefaults();
Q_SIGNALS:
    void changed();
private:
    bool run(const QStringList &arguments, QJsonObject &result);
    QString m_helper;
    QCheckBox *m_enabled;
    QCheckBox *m_toolkits;
    QLabel *m_error;
    QLabel *m_savedNotice;
    bool m_initialEnabled = false;
    bool m_initialToolkits = false;
};
