// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QWidget>

class QCheckBox;
class QLabel;
class DefaultSettingsPage final : public QWidget
{
    Q_OBJECT
public:
    explicit DefaultSettingsPage(QWidget *parent = nullptr, const QString &program = {}, bool embedded = false);
    bool applySettings();
    void restoreDefaults();
Q_SIGNALS:
    void changed();
private:
    QString m_program;
    QCheckBox *m_default;
    QCheckBox *m_metaE;
    QLabel *m_error;
    bool m_initialDefault = false;
    bool m_initialMetaE = false;
};
