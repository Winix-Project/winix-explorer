// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef WINIXEXPLORER_NETWORKLOCATIONS_H
#define WINIXEXPLORER_NETWORKLOCATIONS_H

#include <QDeadlineTimer>
#include <QFile>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QStringList>
#include <QUrl>

#include <functional>
#include <memory>

class QLockFile;
class QProcess;
class KJob;

class NetworkLocations : public QObject
{
    Q_OBJECT

public:
    struct Location {
        QString id;
        QString name;
        QUrl url;
        QString filePath;

        bool operator==(const Location &) const = default;
    };

    struct Mount {
        QString id;
        QString path;
        QString source;
        QString type;

        bool operator==(const Mount &) const = default;
    };

    enum class Action { None, Connect, Disconnect, Reconnect };
    enum class State { Missing, New, Disconnected, Mounted, Unavailable, Occupied, Connecting, Disconnecting, Reconnecting };

    struct Drive {
        QString id;
        QString path;
        QString source;
        QString type;
        QString unit;
        bool saved = false;
        bool unsafeUnitUnmount = false;
        bool fromFstab = false;
        bool userMount = false;
        bool localUnit = false;

        QString name() const;
        bool operator==(const Drive &) const = default;
    };

    struct Space {
        quint64 total = 0;
        quint64 available = 0;
    };

    static NetworkLocations &instance();
    static bool isId(const QString &id);
    const QList<Location> &locations() const;
    Location location(const QString &id) const;
    QString updateShortcut(const QString &id, const QString &name, const QUrl &url);
    QList<Drive> drives() const;
    Drive drive(const QString &id) const;
    QString displayName(const Drive &drive) const;
    QString renameDrive(const QString &id, const QString &name);
    bool canEditDrive(const Drive &drive) const;
    void updateDrive(const Drive &expected, const QUrl &address, QObject *context, std::function<void(const QString &)> done);
    State state(const Drive &drive) const;
    Action connectAction(const Drive &drive) const;
    bool canDisconnect(const Drive &drive) const;
    bool canDisconnectShortcut(const QString &id) const;
    bool shortcutUnavailable(const QString &id) const;
    QString disconnectShortcut(const QString &id);
    void probeShortcut(const QString &id, bool retry = false);
    void operate(const QString &id, Action action, QObject *context, std::function<void(const QString &)> done);
    Space space(const Drive &drive) const;
    void probe(const Drive &drive, bool reconnect = false);
    void reloadConfiguration();

Q_SIGNALS:
    void changed();
    void mountsChanged();
    void driveStateChanged();
    void spaceChanged(const QString &path);
    void disconnected(const QString &path);
    void shortcutDisconnected(const QUrl &url);
    void definitionRemoved(const QString &id);

private Q_SLOTS:
    void refreshSystemdDrives();

private:
    struct Operation {
        Action action = Action::None;
        QPointer<QObject> context;
        std::function<void(const QString &)> done;
        std::shared_ptr<QLockFile> lock;
        QDeadlineTimer reconnectDeadline;
    };

    NetworkLocations();
    void refresh();
    void refreshMounts();
    void refreshConfiguredDrives();
    void updateSavedDrives();
    void removeDrive(const Drive &drive);
    QString mountId(const Drive &drive) const;
    bool isOccupied(const Drive &drive) const;
    void mountDrive(const Drive &drive);
    void unmountDrive(const Drive &drive, const QString &previousMount, Action action);
    void finishOperation(const Drive &drive, const QString &error = {});

    QStringList m_directories;
    QList<Location> m_locations;
    QFile m_mountTable;
    QHash<QString, Mount> m_mounts;
    QHash<QString, QString> m_mountTypes;
    QList<Drive> m_savedDrives;
    QList<Drive> m_fstabDrives;
    QList<Drive> m_systemdDrives;
    QSet<QString> m_interrupted;
    QSet<QString> m_reachableShortcuts;
    QSet<QString> m_unavailableShortcuts;
    QHash<QString, KJob *> m_shortcutProbes;
    QHash<QString, Operation> m_operations;
    QHash<QString, Space> m_space;
    QHash<QString, QProcess *> m_probes;
    QSet<QString> m_unavailable;
    bool m_scanningSystemd = false;
    bool m_scanSystemdAgain = false;
};

#endif
