// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef WINIXEXPLORER_DRIVELETTERS_H
#define WINIXEXPLORER_DRIVELETTERS_H

#include <QHash>
#include <QObject>
#include <QSet>
#include <QStringList>

class KFilePlacesModel;
namespace Solid
{
class Device;
}

class DriveLetters : public QObject
{
    Q_OBJECT

public:
    struct Volume {
        QString id;
        QString disk;
        int partition = 0;
        bool home = false;
        bool systemDisk = false;
        bool removable = false;
    };

    struct Label {
        QString id;
        QString devicePath;
        QString preferredName = {};
        bool operator==(const Label &) const = default;
    };

    static DriveLetters &instance();
    explicit DriveLetters(const QString &configPath);

    void refresh(const KFilePlacesModel &places);
    void update(QList<Volume> volumes, const QStringList &mountIds = {});
    Label forDevice(const Solid::Device &device) const;
    Label forRegistration(const QString &id) const;
    Label system() const;
    Label home() const;

    QChar letter(const QString &id) const;
    QString displayName(const QString &name, const Label &label) const;
    bool showLetters() const;
    bool showDeviceNames() const;
    void setDisplayOptions(bool letters, bool deviceNames);

    QString letterOwner(QChar letter) const;
    QString volumeName(const QString &id) const;
    bool canChangeLetter(const QString &id) const;
    bool canUseLetter(const QString &id, QChar letter) const;
    bool changeLetter(const QString &id, QChar letter, const QString &expectedOwner);

Q_SIGNALS:
    void changed();
    void storageChanged();

private:
    QString m_configPath;
    QString m_mountConfigPath;
    QHash<QString, QString> m_saved;
    QSet<QString> m_removedNetworkDefinitions;
    QMetaObject::Connection m_networkDefinitionConnection;
    QHash<QString, QChar> m_active;
    QHash<QString, QChar> m_mountLetters;
    QHash<QString, Label> m_labels;
    QHash<QString, QString> m_names;
    bool m_showLetters = true;
    bool m_showDeviceNames = true;
};

#endif
