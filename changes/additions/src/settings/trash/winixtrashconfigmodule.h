/*
    SPDX-FileCopyrightText: 2008 Tobias Koenig <tokoe@kde.org>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef WINIXTRASHCONFIGMODULE_H
#define WINIXTRASHCONFIGMODULE_H

#include <KCModule>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFrame;
class QLabel;
class QListWidgetItem;
class QSpinBox;

/**
 * @brief Allow to configure the trash.
 */
class WinixTrashConfigModule : public KCModule
{
    Q_OBJECT

public:
    WinixTrashConfigModule(QWidget *parent, const KPluginMetaData &data);
    ~WinixTrashConfigModule() override;

    void save() override;
    void defaults() override;

private Q_SLOTS:
    void percentChanged(double);
    void trashChanged(int);
    void useTypeChanged();

private:
    void readConfig();
    void writeConfig();
    void setupGui();

    QCheckBox *mUseTimeLimit = nullptr;
    QSpinBox *mDays = nullptr;
    QCheckBox *mUseSizeLimit = nullptr;
    QWidget *mSizeWidget = nullptr;
    QDoubleSpinBox *mPercent = nullptr;
    QLabel *mSizeLabel = nullptr;
    QComboBox *mLimitReachedAction = nullptr;

    QString mCurrentTrash;
    bool trashInitialize;
    bool m_pendingDefaults = false;
    typedef struct {
        bool useTimeLimit;
        int days;
        bool useSizeLimit;
        double percent;
        int actionType;
    } ConfigEntry;

    typedef QMap<QString, ConfigEntry> ConfigMap;
    ConfigMap mConfigMap;
    QMap<int, QString> m_trashMap;
};

#endif // WINIXTRASHCONFIGMODULE_H
