// SPDX-License-Identifier: GPL-2.0-or-later

#include "networklocations.h"
#include "networkmounts.h"
#include "privilegedhelper.h"
#include "thispcconfig.h"

#include <KConfigGroup>
#include <KDesktopFile>
#include <KDirNotify>
#include <KDirWatch>
#include <KLocalizedString>
#include <KSharedConfig>
#include <KIO/StatJob>

#include <QCryptographicHash>
#include <QDBusConnection>
#include <QDir>
#include <QFileInfo>
#include <QLockFile>
#include <QProcess>
#include <QSet>
#include <QSocketNotifier>
#include <QStandardPaths>
#include <QTimer>

#include <algorithm>
#include <functional>
#include <limits>
#include <utility>

#ifdef Q_OS_LINUX
#include <unistd.h>
#endif

namespace
{
const auto networkIdPrefix = QStringLiteral("network:");
using NetworkMounts::fstabPath;
using NetworkMounts::isSmb;
using NetworkMounts::isSshfs;

QString systemProgram(const QString &name)
{
#ifdef Q_OS_LINUX
    if (geteuid() == 0) {
        // Debian and other usr-merged distributions install these tools here.
        return PrivilegedHelper::trustedExecutable(QStringLiteral("/usr/bin/") + name);
    }
#endif
    return QStandardPaths::findExecutable(name);
}

QString systemctl()
{
    return systemProgram(QStringLiteral("systemctl"));
}

void runCommand(QObject *owner,
                const QString &program,
                const QStringList &arguments,
                std::function<void(bool, const QByteArray &, const QString &)> done)
{
    if (program.isEmpty()) {
        done(false, {}, i18nc("@info", "The required system command could not be found."));
        return;
    }
    auto *process = new QProcess(owner);
    QObject::connect(process, &QProcess::finished, owner, [process, done](int code, QProcess::ExitStatus status) {
        done(status == QProcess::NormalExit && code == 0, process->readAllStandardOutput(), QString::fromLocal8Bit(process->readAllStandardError()).trimmed());
        process->deleteLater();
    });
    QObject::connect(process, &QProcess::errorOccurred, owner, [process, done](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            done(false, {}, process->errorString());
            process->deleteLater();
        }
    });
    process->start(program, arguments, QIODevice::ReadOnly);
}

}

NetworkLocations &NetworkLocations::instance()
{
    static NetworkLocations locations;
    return locations;
}

NetworkLocations::NetworkLocations()
{
    auto *watch = new KDirWatch(this);
    connect(watch, &KDirWatch::created, this, &NetworkLocations::refresh);
    connect(watch, &KDirWatch::deleted, this, &NetworkLocations::refresh);
    connect(watch, &KDirWatch::dirty, this, &NetworkLocations::refresh);

    // Use the same search order as KIO's remote:/ worker.
    for (const auto &base : QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation)) {
        const QString path = QDir(base).filePath(QStringLiteral("remoteview"));
        m_directories.append(path);
        watch->addDir(path, KDirWatch::WatchFiles);
    }

    auto *notify = new org::kde::KDirNotify(QString(), QString(), QDBusConnection::sessionBus(), this);
    connect(notify, &org::kde::KDirNotify::FilesAdded, this, [this](const QString &directory) {
        if (QUrl(directory) == QUrl(QStringLiteral("remote:/"))) {
            refresh();
        }
    });
    refresh();

#ifdef Q_OS_LINUX
    // The kernel signals mount and unmount as POLLPRI on this file.
    m_mountTable.setFileName(QStringLiteral("/proc/self/mountinfo"));
    if (m_mountTable.open(QIODevice::ReadOnly)) {
        auto *mountNotifier = new QSocketNotifier(m_mountTable.handle(), QSocketNotifier::Exception, this);
        connect(mountNotifier, &QSocketNotifier::activated, this, &NetworkLocations::refreshMounts);
        refreshMounts();
    }

    auto *fstabWatch = new KDirWatch(this);
    connect(fstabWatch, &KDirWatch::created, this, &NetworkLocations::refreshConfiguredDrives);
    connect(fstabWatch, &KDirWatch::deleted, this, &NetworkLocations::refreshConfiguredDrives);
    connect(fstabWatch, &KDirWatch::dirty, this, &NetworkLocations::refreshConfiguredDrives);
    fstabWatch->addFile(fstabPath);
    refreshConfiguredDrives();
    QDBusConnection::systemBus().connect(QStringLiteral("org.freedesktop.systemd1"),
                                        QStringLiteral("/org/freedesktop/systemd1"),
                                        QStringLiteral("org.freedesktop.systemd1.Manager"),
                                        QStringLiteral("UnitFilesChanged"),
                                        this,
                                        SLOT(refreshSystemdDrives()));
    refreshSystemdDrives();
#endif
}

void NetworkLocations::reloadConfiguration()
{
#ifdef Q_OS_LINUX
    refreshConfiguredDrives();
    refreshSystemdDrives();
    refreshMounts();
#endif
}

bool NetworkLocations::isId(const QString &id)
{
    return id.startsWith(networkIdPrefix);
}

const QList<NetworkLocations::Location> &NetworkLocations::locations() const
{
    return m_locations;
}

NetworkLocations::Location NetworkLocations::location(const QString &id) const
{
    const auto found = std::find_if(m_locations.cbegin(), m_locations.cend(), [&id](const Location &entry) { return entry.id == id; });
    return found == m_locations.cend() ? Location{} : *found;
}

QString NetworkLocations::updateShortcut(const QString &id, const QString &name, const QUrl &url)
{
    refresh();
    if (!canDisconnectShortcut(id)) {
        return i18nc("@info", "This network location can no longer be edited.");
    }
    if (name.trimmed().isEmpty() || !url.isValid() || url.scheme().isEmpty() || url.host().isEmpty() || url.isLocalFile()) {
        return i18nc("@info", "Enter a name and a network address, such as smb://server/share.");
    }
    // Keep legacy KNetAttach connections intact on a name-only edit, but
    // never introduce new plaintext credentials into a desktop shortcut.
    if (!url.password().isEmpty() && url != location(id).url) {
        return i18nc("@info", "Enter a network address without a password. You can authenticate when opening the location.");
    }
    KDesktopFile shortcut(location(id).filePath);
    auto group = shortcut.desktopGroup();
    // An old localized name must not override the name chosen in this dialog.
    for (const auto &key : group.keyList()) {
        if (key.startsWith(QLatin1String("Name["))) {
            group.deleteEntry(key);
        }
    }
    group.writeEntry("Name", name.trimmed());
    group.writeEntry("URL", url.toString(QUrl::FullyEncoded));
    if (!shortcut.sync()) {
        return i18nc("@info", "Could not save the network location.");
    }
    refresh();
    return {};
}

QString NetworkLocations::Drive::name() const
{
    return path.section(QLatin1Char('/'), -1);
}

QString NetworkLocations::displayName(const Drive &drive) const
{
    return KSharedConfig::openConfig()->group(QStringLiteral("This PC Network Drive Names"))
        .readEntry(NetworkMounts::settingsId(drive), drive.name());
}

QString NetworkLocations::renameDrive(const QString &id, const QString &name)
{
    const auto current = drive(id);
    if (current.id.isEmpty()) {
        return i18nc("@info", "This network drive is no longer available.");
    }
    if (name.trimmed().isEmpty()) {
        return i18nc("@info", "Enter a name for this network drive.");
    }
    auto config = KSharedConfig::openConfig();
    config->group(QStringLiteral("This PC Network Drive Names")).writeEntry(NetworkMounts::settingsId(current), name.trimmed());
    if (!config->sync()) {
        return i18nc("@info", "Could not save the network drive name.");
    }
    Q_EMIT mountsChanged();
    return {};
}

QList<NetworkLocations::Drive> NetworkLocations::drives() const
{
    auto drives = m_savedDrives;
    for (const auto &mount : m_mounts) {
        if (std::none_of(m_savedDrives.cbegin(), m_savedDrives.cend(), [this, &mount](const Drive &drive) {
                return drive.path == mount.path && mountId(drive) == mount.id;
            })) {
            drives.append({mount.id, mount.path, mount.source, mount.type, {}});
        }
    }
    return drives;
}

NetworkLocations::Drive NetworkLocations::drive(const QString &id) const
{
    const auto saved = std::find_if(m_savedDrives.cbegin(), m_savedDrives.cend(), [&id](const Drive &entry) {
        return entry.id == id;
    });
    if (saved != m_savedDrives.cend()) {
        return *saved;
    }
    for (const auto &mount : m_mounts) {
        if (mount.id != id) {
            continue;
        }
        const bool hasDefinition = std::any_of(m_savedDrives.cbegin(), m_savedDrives.cend(), [this, &mount](const Drive &entry) {
            return entry.path == mount.path && mountId(entry) == mount.id;
        });
        if (!hasDefinition) {
            return {mount.id, mount.path, mount.source, mount.type, {}};
        }
        break;
    }
    return {};
}

void NetworkLocations::refreshMounts()
{
    if (!m_mountTable.seek(0)) {
        return;
    }

    // Reading the mount table does not touch remote filesystems.
    auto [mounts, types] = NetworkMounts::readMountTable(m_mountTable);
    if (m_mountTable.error() != QFileDevice::NoError) {
        return;
    }

    const bool occupiedChanged = std::any_of(m_savedDrives.cbegin(), m_savedDrives.cend(), [this, &types](const Drive &drive) {
        return types.value(drive.path) != m_mountTypes.value(drive.path);
    });
    m_mountTypes = std::move(types);
    if (m_mounts != mounts || occupiedChanged) {
        for (const auto &old : m_mounts) {
            if (mounts.value(old.path).id != old.id) {
                m_space.remove(old.id);
                m_unavailable.remove(old.id);
            }
        }
        for (const auto &drive : m_savedDrives) {
            if (mounts.value(drive.path).source == drive.source && !mounts.value(drive.path).id.isEmpty()) {
                m_interrupted.remove(drive.id);
            } else if (!mountId(drive).isEmpty() && !m_operations.contains(drive.path)) {
                m_interrupted.insert(drive.id);
            }
        }
        m_mounts = std::move(mounts);
        Q_EMIT mountsChanged();
    }
}

void NetworkLocations::refreshConfiguredDrives()
{
    m_fstabDrives = NetworkMounts::readFstab();
    updateSavedDrives();
}

void NetworkLocations::refreshSystemdDrives()
{
    if (m_scanningSystemd) {
        m_scanSystemdAgain = true;
        return;
    }
    const auto program = systemctl();
    if (program.isEmpty() || !QFile::exists(QStringLiteral("/run/systemd/system"))) {
        return;
    }
    m_scanningSystemd = true;
    const auto finish = [this] {
        m_scanningSystemd = false;
        if (std::exchange(m_scanSystemdAgain, false)) {
            refreshSystemdDrives();
        }
    };
    runCommand(this,
               program,
               {QStringLiteral("list-unit-files"), QStringLiteral("--type=mount"), QStringLiteral("--no-legend"), QStringLiteral("--no-pager"), QStringLiteral("--plain")},
               [this, program, finish](bool success, const QByteArray &output, const QString &) {
                   QStringList args{QStringLiteral("show"),
                                    QStringLiteral("--no-pager"),
                                    QStringLiteral("--property=Id,LoadState,FragmentPath,SourcePath,DropInPaths,Where,What,Type,ForceUnmount,LazyUnmount"),
                                    QStringLiteral("--")};
                   const auto units = NetworkMounts::systemdMountUnits(output);
                   if (!success || units.isEmpty()) {
                       if (success) {
                           m_systemdDrives.clear();
                           updateSavedDrives();
                       }
                       finish();
                       return;
                   }
                   args.append(units);
                   runCommand(this, program, args, [this, finish](bool success, const QByteArray &output, const QString &) {
                       if (success) {
                           m_systemdDrives = NetworkMounts::readSystemdMounts(output);
                           updateSavedDrives();
                       }
                       finish();
                   });
               });
}

void NetworkLocations::updateSavedDrives()
{
    const auto drives = NetworkMounts::mergeDefinitions(m_fstabDrives, m_systemdDrives);
    if (m_savedDrives != drives) {
        m_savedDrives = drives;
        m_interrupted.removeIf([this](const QString &id) {
            return std::none_of(m_savedDrives.cbegin(), m_savedDrives.cend(), [&id](const Drive &drive) { return drive.id == id; });
        });
        Q_EMIT changed();
    }
}

QString NetworkLocations::mountId(const Drive &drive) const
{
    const auto mount = m_mounts.constFind(drive.path);
    if (mount == m_mounts.cend()) {
        return {};
    }
    if (!drive.saved) {
        return mount->id == drive.id ? mount->id : QString();
    }
    return drive.source == mount->source && isSmb(drive.type) == isSmb(mount->type) ? mount->id : QString();
}

bool NetworkLocations::isOccupied(const Drive &drive) const
{
    const auto type = m_mountTypes.value(drive.path);
    return !type.isEmpty() && type != QLatin1String("autofs") && mountId(drive).isEmpty();
}

NetworkLocations::State NetworkLocations::state(const Drive &drive) const
{
    if (drive.id.isEmpty()) {
        return State::Missing;
    }
    const auto operation = m_operations.constFind(drive.path);
    switch (operation == m_operations.cend() ? Action::None : operation->action) {
    case Action::Connect:
        return State::Connecting;
    case Action::Disconnect:
        return State::Disconnecting;
    case Action::Reconnect:
        return State::Reconnecting;
    case Action::None:
        break;
    }
    const auto mounted = mountId(drive);
    if (!mounted.isEmpty()) {
        return m_unavailable.contains(mounted) ? State::Unavailable : State::Mounted;
    }
    if (isOccupied(drive)) {
        return State::Occupied;
    }
    return m_interrupted.contains(drive.id) ? State::Disconnected : State::New;
}

NetworkLocations::Action NetworkLocations::connectAction(const Drive &drive) const
{
    if (!drive.saved) {
        return Action::None;
    }
    switch (state(drive)) {
    case State::New:
        return Action::Connect;
    case State::Disconnected:
        return Action::Reconnect;
    case State::Unavailable:
        return drive.unsafeUnitUnmount ? Action::None : Action::Reconnect;
    default:
        return Action::None;
    }
}

bool NetworkLocations::canDisconnect(const Drive &drive) const
{
    const auto status = state(drive);
    const bool removable = !drive.saved || drive.fromFstab || drive.localUnit;
    return removable && (status == State::Mounted || status == State::Unavailable || (drive.saved && status == State::Disconnected));
}

bool NetworkLocations::canEditDrive(const Drive &drive) const
{
    return drive.saved && (drive.fromFstab || drive.localUnit) && !drive.unsafeUnitUnmount
        && !m_operations.contains(drive.path) && !NetworkMounts::address(drive).isEmpty();
}

void NetworkLocations::updateDrive(const Drive &expected, const QUrl &address, QObject *context,
                                  std::function<void(const QString &)> done)
{
    refreshConfiguredDrives();
    refreshMounts();
    if (drive(expected.id) != expected || !canEditDrive(expected)) {
        done(i18nc("@info", "The network drive changed. Reopen its connection settings."));
        return;
    }
    const auto source = NetworkMounts::source(expected, address);
    if (source.isEmpty()) {
        done(i18nc("@info", "Enter a network address using the same protocol, without a password or port. Existing mount options are retained."));
        return;
    }
    if (source == expected.source) {
        done({});
        return;
    }
#ifdef THISPC_NETWORK_HELPER
    const auto helper = PrivilegedHelper::trustedExecutable(QString::fromLocal8Bit(THISPC_NETWORK_HELPER));
    const auto pkexec = QStandardPaths::findExecutable(QStringLiteral("pkexec"), {QStringLiteral("/usr/bin")});
    const bool authorized = geteuid() == 0;
    if (!helper.isEmpty() && (authorized || !pkexec.isEmpty())) {
        const auto key = QCryptographicHash::hash(expected.path.toUtf8(), QCryptographicHash::Sha256).toHex();
        const QDir runtime(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation));
        auto lock = std::make_shared<QLockFile>(runtime.filePath(QStringLiteral("winixexplorer-network-%1.lock").arg(QString::fromLatin1(key))));
        lock->setStaleLockTime(0);
        if (!lock->tryLock()) {
            done(i18nc("@info", "Another window is changing this network drive."));
            return;
        }
        QStringList arguments{QStringLiteral("--update-source"), expected.fromFstab ? QStringLiteral("fstab") : expected.unit,
                              expected.path, expected.source, expected.type, source};
        if (!authorized) {
            arguments.prepend(helper);
        }
        runCommand(this, authorized ? helper : pkexec, arguments,
                   [this, expected, context = QPointer<QObject>(context), done = std::move(done), lock](bool success, const QByteArray &, const QString &detail) {
            if (success) {
                m_systemdDrives.removeIf([&](const Drive &entry) { return entry.id == expected.id; });
                Q_EMIT definitionRemoved(expected.id);
                reloadConfiguration();
                Q_EMIT disconnected(expected.path);
            }
            lock->unlock();
            if (context) {
                done(success ? QString() : i18nc("@info", "Could not save the network connection. %1", detail));
            }
        });
        return;
    }
#endif
    done(i18nc("@info", "Saving connection settings requires the system-installed Winix Explorer network-drive helper and Polkit."));
}

void NetworkLocations::operate(const QString &id, Action action, QObject *context, std::function<void(const QString &)> done)
{
    refreshConfiguredDrives();
    refreshMounts();
    const auto entry = drive(id);
    const auto canOperate = [&] {
        return action != Action::None && (action == Action::Disconnect ? canDisconnect(entry) : connectAction(entry) == action);
    };
    if (!canOperate()) {
        done(i18nc("@info", "The network drive's state changed. Open its menu again."));
        return;
    }
    const auto key = QCryptographicHash::hash(entry.path.toUtf8(), QCryptographicHash::Sha256).toHex();
    const QDir runtime(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation));
    auto lock = std::make_shared<QLockFile>(runtime.filePath(QStringLiteral("winixexplorer-network-%1.lock").arg(QString::fromLatin1(key))));
    lock->setStaleLockTime(0);
    if (!lock->tryLock()) {
        done(i18nc("@info", "Could not start the operation on %1. Check whether another Winix Explorer window is changing this drive.", entry.name()));
        return;
    }
    refreshMounts();
    if (!canOperate()) {
        done(i18nc("@info", "The network drive's state changed. Open its menu again."));
        return;
    }
    m_operations.insert(entry.path, {action, context, std::move(done), std::move(lock), QDeadlineTimer(15000)});
    Q_EMIT driveStateChanged();
    const auto previousMount = mountId(entry);
    if (auto *probe = m_probes.take(previousMount)) {
        probe->kill();
    }
    if (action == Action::Disconnect && entry.saved) {
        removeDrive(entry);
        return;
    }
    if (previousMount.isEmpty()) {
        mountDrive(entry);
    } else if (action == Action::Reconnect && isSmb(entry.type)) {
        // CIFS reconnects in the kernel. Give that connection a chance to recover in place.
        probe(entry, true);
    } else {
        unmountDrive(entry, previousMount, action);
    }
}

void NetworkLocations::removeDrive(const Drive &drive)
{
#ifdef THISPC_NETWORK_HELPER
    const auto helper = PrivilegedHelper::trustedExecutable(QString::fromLocal8Bit(THISPC_NETWORK_HELPER));
    const auto pkexec = QStandardPaths::findExecutable(QStringLiteral("pkexec"), {QStringLiteral("/usr/bin")});
    const bool alreadyAuthorized = geteuid() == 0;
    if (!helper.isEmpty() && (alreadyAuthorized || !pkexec.isEmpty())) {
        const auto definition = drive.fromFstab ? QStringLiteral("fstab") : drive.unit;
        QStringList arguments{definition, drive.path, drive.source, drive.type};
        if (!alreadyAuthorized) {
            arguments.prepend(helper);
        }
        runCommand(this, alreadyAuthorized ? helper : pkexec, arguments, [this, drive](bool success, const QByteArray &, const QString &detail) {
            refreshMounts();
            if (!success) {
                if (mountId(drive).isEmpty()) {
                    m_interrupted.insert(drive.id);
                }
                finishOperation(drive, i18nc("@info", "Could not disconnect %1. %2", drive.name(), detail));
                return;
            }
            m_systemdDrives.removeIf([&drive](const Drive &entry) { return entry.id == drive.id; });
            auto history = KSharedConfig::openConfig()->group(QStringLiteral("This PC Connected Network Drives"));
            history.deleteEntry(drive.id);
            history.sync();
            Q_EMIT definitionRemoved(drive.id);
            refreshConfiguredDrives();
            refreshSystemdDrives();
            Q_EMIT disconnected(drive.path);
            finishOperation(drive);
        });
        return;
    }
#endif
    finishOperation(drive, i18nc("@info", "The Winix Explorer network-drive helper or Polkit is missing."));
}

bool NetworkLocations::canDisconnectShortcut(const QString &id) const
{
    const auto entry = std::find_if(m_locations.cbegin(), m_locations.cend(), [&id](const Location &location) { return location.id == id; });
    if (entry == m_locations.cend()) {
        return false;
    }
    const QFileInfo file(entry->filePath);
    const auto userDirectory = QDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)).filePath(QStringLiteral("remoteview"));
    if (!file.isFile() || file.isSymLink() || !file.isWritable() || file.absolutePath() != userDirectory) {
        return false;
    }
    // Deleting a user file must not reveal a second definition under the same identity.
    return std::none_of(m_directories.cbegin(), m_directories.cend(), [&](const QString &directory) {
        return directory != userDirectory && QFile::exists(QDir(directory).filePath(file.fileName()));
    });
}

QString NetworkLocations::disconnectShortcut(const QString &id)
{
    refresh();
    if (!canDisconnectShortcut(id)) {
        return i18nc("@info", "This network shortcut can no longer be removed.");
    }
    const auto entry = *std::find_if(m_locations.cbegin(), m_locations.cend(), [&id](const Location &location) { return location.id == id; });
    QFile file(entry.filePath);
    if (!file.remove()) {
        return i18nc("@info", "Could not disconnect %1. %2", entry.name, file.errorString());
    }
    if (auto *job = m_shortcutProbes.take(id)) {
        job->kill();
    }
    m_reachableShortcuts.remove(id);
    m_unavailableShortcuts.remove(id);
    Q_EMIT definitionRemoved(id);
    refresh();
    Q_EMIT shortcutDisconnected(entry.url);
    return {};
}

bool NetworkLocations::shortcutUnavailable(const QString &id) const
{
    return m_unavailableShortcuts.contains(id);
}

void NetworkLocations::probeShortcut(const QString &id, bool retry)
{
    const auto entry = std::find_if(m_locations.cbegin(), m_locations.cend(), [&id](const Location &location) { return location.id == id; });
    if (entry == m_locations.cend() || (entry->url.scheme() != QLatin1String("smb") && entry->url.scheme() != QLatin1String("sftp"))
        || (retry && !shortcutUnavailable(id))) {
        return;
    }
    const auto url = entry->url;
    if (auto *pending = m_shortcutProbes.value(id)) {
        if (!retry) {
            return;
        }
        pending->kill();
    }
    auto *job = KIO::stat(url, KIO::HideProgressInfo);
    m_shortcutProbes.insert(id, job);
    if (!retry) {
        job->setUiDelegate(nullptr);
        job->addMetaData(QStringLiteral("no-auth-prompt"), QStringLiteral("true"));
        QTimer::singleShot(8000, job, [job] { job->kill(KJob::EmitResult); });
    }
    connect(job, &KJob::result, this, [this, id, url](KJob *job) {
        m_shortcutProbes.remove(id);
        if (std::none_of(m_locations.cbegin(), m_locations.cend(), [&id, &url](const Location &location) { return location.id == id && location.url == url; })) {
            return;
        }
        const bool wasUnavailable = shortcutUnavailable(id);
        if (!job->error()) {
            m_reachableShortcuts.insert(id);
            m_unavailableShortcuts.remove(id);
        } else if (m_reachableShortcuts.contains(id)) {
            m_unavailableShortcuts.insert(id);
        }
        if (wasUnavailable != shortcutUnavailable(id)) {
            Q_EMIT driveStateChanged();
        }
    });
}

void NetworkLocations::mountDrive(const Drive &drive)
{
    if (!mountId(drive).isEmpty()) {
        finishOperation(drive);
        return;
    }
    if (isOccupied(drive)) {
        finishOperation(drive, i18nc("@info", "Another filesystem is using %1.", drive.path));
        return;
    }
    const bool managedBySystemd = !drive.unit.isEmpty();
    const auto program = managedBySystemd ? systemctl() : systemProgram(QStringLiteral("mount"));
    const QStringList args = managedBySystemd ? QStringList{QStringLiteral("start"), QStringLiteral("--"), drive.unit}
                                              : QStringList{QStringLiteral("--"), drive.path};
    runCommand(this, program, args, [this, drive](bool success, const QByteArray &, const QString &detail) {
        refreshMounts();
        if (!mountId(drive).isEmpty()) {
            finishOperation(drive);
        } else if (!success && !detail.isEmpty()) {
            finishOperation(drive, i18nc("@info", "Could not connect %1. %2", drive.name(), detail));
        } else {
            finishOperation(drive, i18nc("@info", "%1 was not mounted at %2.", drive.name(), drive.path));
        }
    });
}

void NetworkLocations::unmountDrive(const Drive &drive, const QString &previousMount, Action action)
{
    const bool managedBySystemd = !drive.unit.isEmpty();
    QString program = systemProgram(QStringLiteral("umount"));
    QStringList args{QStringLiteral("--"), drive.path};
    if (managedBySystemd) {
        program = systemctl();
        args = {QStringLiteral("stop"), QStringLiteral("--"), drive.unit};
    } else if (!drive.saved && isSshfs(drive.type)) {
        auto fuse = systemProgram(QStringLiteral("fusermount3"));
        if (fuse.isEmpty()) {
            fuse = systemProgram(QStringLiteral("fusermount"));
        }
        if (!fuse.isEmpty()) {
            program = fuse;
            args.prepend(QStringLiteral("-u"));
        }
    }
    runCommand(this, program, args, [this, drive, previousMount, action](bool, const QByteArray &, const QString &detail) {
        refreshMounts();
        if (m_mounts.value(drive.path).id == previousMount) {
            finishOperation(drive, detail.isEmpty() ? i18nc("@info", "Could not disconnect %1.", drive.name())
                                                   : i18nc("@info", "Could not disconnect %1. %2", drive.name(), detail));
            return;
        }
        Q_EMIT disconnected(drive.path);
        if (action == Action::Reconnect) {
            // Re-read the definition after unmounting. It may have changed during authentication.
            const auto current = this->drive(drive.id);
            if (current != drive) {
                finishOperation(drive, i18nc("@info", "The mount configuration for %1 changed. Open its menu again.", drive.name()));
            } else {
                mountDrive(current);
            }
        } else {
            finishOperation(drive);
        }
    });
}

void NetworkLocations::finishOperation(const Drive &drive, const QString &error)
{
    const auto operation = m_operations.take(drive.path);
    if (!operation.lock) {
        return;
    }
    operation.lock->unlock();
    if (operation.action == Action::Reconnect && !error.isEmpty() && mountId(drive).isEmpty()) {
        m_interrupted.insert(drive.id);
    }
    Q_EMIT driveStateChanged();
    if (operation.context) {
        operation.done(error);
    }
}

NetworkLocations::Space NetworkLocations::space(const Drive &drive) const
{
    return m_space.value(mountId(drive));
}

void NetworkLocations::probe(const Drive &drive, bool reconnect)
{
    const auto id = mountId(drive);
    if (reconnect && !m_operations.contains(drive.path)) {
        return;
    }
    if (id.isEmpty()) {
        if (reconnect) {
            mountDrive(drive);
        }
        return;
    }
    if ((!reconnect && m_operations.contains(drive.path)) || m_probes.contains(id)) {
        return;
    }
    const auto stat = systemProgram(QStringLiteral("stat"));
    if (stat.isEmpty()) {
        if (reconnect) {
            finishOperation(drive, i18nc("@info", "Could not check the connection to %1.", drive.name()));
        }
        return;
    }
    auto *process = new QProcess(this);
    m_probes.insert(id, process);
    auto *timer = new QTimer(process);
    timer->setSingleShot(true);
    const auto report = [this, drive, id, reconnect](bool accessible, Space space = {}) {
        if (m_mounts.value(drive.path).id != id) {
            if (reconnect) {
                refreshMounts();
                if (!isOccupied(drive)) {
                    mountDrive(drive);
                } else {
                    finishOperation(drive, i18nc("@info", "Another filesystem is using %1.", drive.path));
                }
            }
            return;
        }
        if (!reconnect && m_operations.contains(drive.path)) {
            return;
        }
        if (reconnect && !accessible && !m_operations.value(drive.path).reconnectDeadline.hasExpired()) {
            QTimer::singleShot(750, this, [this, drive] { probe(drive, true); });
            return;
        }
        const bool wasUnavailable = m_unavailable.contains(id);
        if (accessible) {
            m_unavailable.remove(id);
            m_space.insert(id, space);
        } else {
            m_unavailable.insert(id);
            m_space.remove(id);
        }
        if (wasUnavailable == accessible) {
            Q_EMIT driveStateChanged();
        }
        Q_EMIT spaceChanged(drive.path);
        if (reconnect) {
            finishOperation(drive, accessible ? QString() : i18nc("@info", "%1 is still unavailable.", drive.name()));
        }
    };
    connect(timer, &QTimer::timeout, process, [this, id, process, reconnect, report] {
        if (m_probes.value(id) != process) {
            return;
        }
        if (reconnect) {
            m_probes.remove(id);
        }
        report(false);
        process->kill();
    });
    connect(process, &QProcess::finished, this, [this, id, process, timer, report](int code, QProcess::ExitStatus status) {
        if (m_probes.value(id) != process) {
            process->deleteLater();
            return;
        }
        m_probes.remove(id);
        const bool beforeTimeout = timer->isActive();
        timer->stop();
        if (beforeTimeout) {
            if (code == 0 && status == QProcess::NormalExit) {
                const auto fields = process->readAllStandardOutput().simplified().split(' ');
                Space space;
                if (fields.size() == 3) {
                    const auto blockSize = fields[0].toULongLong();
                    const auto blocks = fields[1].toULongLong();
                    if (blockSize && blocks <= std::numeric_limits<quint64>::max() / blockSize) {
                        space = {blocks * blockSize, std::min(blocks, fields[2].toULongLong()) * blockSize};
                    }
                }
                report(true, space);
            } else {
                report(false);
            }
        }
        process->deleteLater();
    });
    connect(process, &QProcess::errorOccurred, this, [this, id, process, timer, reconnect, report](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            timer->stop();
            if (m_probes.value(id) == process) {
                m_probes.remove(id);
                if (reconnect) {
                    report(false);
                }
            }
            process->deleteLater();
        }
    });
    process->setStandardErrorFile(QProcess::nullDevice());
    timer->start(reconnect ? 2500 : 5000);
    process->start(stat, {QStringLiteral("-f"), QStringLiteral("-c"), QStringLiteral("%S %b %a"), QStringLiteral("--"), drive.path}, QIODevice::ReadOnly);
}

void NetworkLocations::refresh()
{
    QList<Location> locations;
    QSet<QString> seen;
    for (const auto &path : std::as_const(m_directories)) {
        const QDir directory(path);
        const auto files = directory.entryList({QStringLiteral("*.desktop")}, QDir::Files | QDir::Readable);
        for (const auto &file : files) {
            if (seen.contains(file)) {
                continue;
            }
            const KDesktopFile shortcut(directory.filePath(file));
            const auto name = shortcut.readName();
            const QUrl url(shortcut.readUrl());
            // Hostless links in remoteview launch discovery or portable-device browsers.
            if (!shortcut.hasLinkType() || name.isEmpty() || !url.isValid() || url.scheme().isEmpty() || url.host().isEmpty() || url.isLocalFile()) {
                continue;
            }
            seen.insert(file);
            const auto id = networkIdPrefix + QString::fromLatin1(QCryptographicHash::hash(file.toUtf8(), QCryptographicHash::Sha256).toHex());
            locations.append({id, name, url, directory.filePath(file)});
        }
    }
    if (m_locations != locations) {
        for (const auto &old : m_locations) {
            if (std::none_of(locations.cbegin(), locations.cend(), [&old](const Location &entry) { return entry.id == old.id && entry.url == old.url; })) {
                if (auto *job = m_shortcutProbes.take(old.id)) {
                    job->kill();
                }
                m_reachableShortcuts.remove(old.id);
                m_unavailableShortcuts.remove(old.id);
            }
        }
        m_locations = std::move(locations);
        Q_EMIT changed();
    }
}
