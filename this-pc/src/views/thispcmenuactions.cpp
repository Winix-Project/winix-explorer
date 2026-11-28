// SPDX-License-Identifier: GPL-2.0-or-later

#include "thispcmenuactions.h"
#include "plugins/contextmenuplugin.h"
#include "plugins/registeredvolumeurl.h"
#include "storage/placesgrouping.h"
#include "storage/startpinning.h"

#include <KFilePlacesModel>
#include <KConfigGroup>
#include <KDesktopFile>
#include <KIO/ApplicationLauncherJob>
#include <KIO/DesktopExecParser>
#include <KIO/Global>
#include <KIO/JobUiDelegateFactory>
#include <KIO/StatJob>
#include <KLocalizedString>
#include <KMessageBox>
#include <KService>
#include <KTerminalLauncherJob>

#include <QCoreApplication>
#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QImage>
#include <QSaveFile>
#include <QStandardPaths>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QFileInfo>
#include <QMenu>
#include <QPointer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTimer>

namespace
{
using WinixExplorer::StartPinning::addStartAction;
using WinixExplorer::StartPinning::saveDriveIcon;

QAction *createApplicationAction(QWidget &parent, const KService::Ptr &service, const QIcon &icon, const QString &text)
{
    if (!service) {
        return nullptr;
    }

    auto *action = new QAction(icon, text, &parent);
    QObject::connect(action, &QAction::triggered, &parent, [&parent, service] {
        auto *job = new KIO::ApplicationLauncherJob(service, &parent);
        job->setUiDelegate(KIO::createDefaultJobUiDelegate(KJobUiDelegate::AutoHandlingEnabled, &parent));
        job->start();
    });
    return action;
}

QModelIndex placeForUrl(const KFilePlacesModel &places, const QUrl &url)
{
    // Devices are separate from explicit Places pins. Include hidden Places bookmarks.
    for (int row = 0; row < places.rowCount(); ++row) {
        const auto index = places.index(row, 0);
        const auto group = places.groupType(index);
        const bool bookmarkGroup = group == KFilePlacesModel::PlacesType || (!url.isLocalFile() && group == KFilePlacesModel::RemoteType);
        if (!places.isDevice(index) && bookmarkGroup
            && places.url(index).matches(url, QUrl::StripTrailingSlash)) {
            return index;
        }
    }
    return {};
}


}

namespace
{
void launchTerminal(QWidget &parent, const QString &path)
{
    if (!QFileInfo(path).isDir()) {
        KMessageBox::error(&parent, i18nc("@info", "The folder for this terminal is no longer available."));
        return;
    }
    auto *job = new KTerminalLauncherJob(QString(), &parent);
    job->setWorkingDirectory(path);
    job->setUiDelegate(KIO::createDefaultJobUiDelegate(KJobUiDelegate::AutoHandlingEnabled, &parent));
    job->start();
}

void requestNetworkPath(QWidget &parent, const QUrl &url, bool checkedAccess,
                        std::function<void(const QString &, const QString &)> done)
{
    auto request = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KIOFuse"), QStringLiteral("/org/kde/KIOFuse"),
                                                  QStringLiteral("org.kde.KIOFuse.VFS"), QStringLiteral("mountUrl"));
    request << url.toString(QUrl::FullyEncoded);
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(request, 120000), &parent);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, &parent, [&parent, url, checkedAccess, done, watcher] {
        const QDBusPendingReply<QString> reply = *watcher;
        watcher->deleteLater();
        if (reply.isError()) {
            if (!checkedAccess && reply.error().name() == QLatin1String("org.kde.KIOFuse.VFS.Error.CannotMount")) {
                // The daemon has no application window for authentication. Give native KIO
                // one chance to obtain credentials before retrying the same URL.
                auto *job = KIO::stat(url, KIO::StatJob::SourceSide, KIO::StatBasic, KIO::HideProgressInfo);
                job->setUiDelegate(KIO::createDefaultJobUiDelegate(KJobUiDelegate::AutoHandlingDisabled, &parent));
                QObject::connect(job, &KJob::result, &parent, [&parent, url, done, job] {
                    if (job->error()) {
                        done({}, job->errorString());
                    } else {
                        requestNetworkPath(parent, url, true, done);
                    }
                });
                return;
            }
            done({}, reply.error().message());
            return;
        }
        const auto path = reply.value();
        if (path.isEmpty() || !QDir::isAbsolutePath(path) || !QFileInfo(path).isDir()) {
            done({}, i18nc("@info", "The local folder for this network location is not available."));
            return;
        }
        done(path, {});
    });
}
}

void ThisPc::resolveNetworkLocalPath(QWidget &parent, const QUrl &url, std::function<void(const QString &, const QString &)> done)
{
    if (!url.isValid() || url.host().isEmpty() || url.isLocalFile()) {
        done({}, i18nc("@info", "The network address is no longer available."));
        return;
    }
    requestNetworkPath(parent, url, false, std::move(done));
}

QAction *ThisPc::addOpenTerminalAction(QMenu &menu, QWidget &parent, const QUrl &url, std::function<QUrl()> currentUrl)
{
    const bool remote = url.isValid() && !url.isLocalFile() && !url.scheme().isEmpty() && !url.host().isEmpty();
    if (!remote && (!url.isLocalFile() || !QFileInfo(url.toLocalFile()).isDir())) {
        return nullptr;
    }

    auto *terminal = menu.addAction(i18nc("@action:inmenu", "Open in Terminal"), &parent, [&parent, initialUrl = url, currentUrl] {
        const auto url = currentUrl ? currentUrl() : initialUrl;
        if (url.isEmpty() || !url.isValid()) {
            KMessageBox::error(&parent, i18nc("@info", "The folder for this terminal is no longer available."));
            return;
        }
        const bool remote = !url.isLocalFile();
        if (!remote) {
            launchTerminal(parent, url.toLocalFile());
            return;
        }
        ThisPc::resolveNetworkLocalPath(parent, url, [&parent](const QString &path, const QString &error) {
            if (!error.isEmpty()) {
                KMessageBox::error(&parent, i18nc("@info", "Could not open this network location in a terminal. Check that you can open the share and sign in, then try again. %1", error));
                return;
            }
            launchTerminal(parent, path);
        });
    });
    if (remote) {
        auto *bus = QDBusConnection::sessionBus().interface();
        const QString service = QStringLiteral("org.kde.KIOFuse");
        const bool available = bus && (bus->isServiceRegistered(service).value() || bus->activatableServiceNames().value().contains(service));
        terminal->setEnabled(available);
        if (!available) {
            terminal->setToolTip(i18nc("@info:tooltip", "Opening a terminal for this network location requires KIO Fuse."));
        }
    }
    WinixExplorer::ContextMenu::mark(terminal, "open terminal");
    return terminal;
}

namespace
{
QAction *addPlacesAction(QMenu &menu, QWidget &parent, KFilePlacesModel &places, const QUrl &url, const QString &label,
                        const QIcon &icon, bool drive)
{
    auto *pinPlaces = menu.addAction(i18nc("@action:inmenu", "Pin to Places"), &parent,
                                    [&parent, places = QPointer<KFilePlacesModel>(&places), url, label, icon, drive] {
        if (!places) {
            return;
        }
        const QString iconName = drive ? saveDriveIcon(url, icon) : KIO::iconNameForUrl(url);
        if (drive && iconName.isEmpty()) {
            KMessageBox::error(&parent, i18nc("@info", "Could not pin the drive to Places."));
            return;
        }
        auto index = placeForUrl(*places, url);
        if (!index.isValid()) {
            places->addPlace(label, url, iconName);
        } else if (drive) {
            // Re-pinning snapshots the current drive label and artwork without duplicating it.
            places->editPlace(index, label, url, iconName);
        }
        index = placeForUrl(*places, url);
        if (index.isValid() && !url.isLocalFile() && !url.host().isEmpty()) {
            WinixExplorer::PlacesGrouping::pin(*places, index);
            return;
        }
        if (index.isValid() && places->isGroupHidden(index)) {
            places->setGroupHidden(places->groupType(index), false);
        }
        index = placeForUrl(*places, url);
        if (index.isValid() && places->isHidden(index)) {
            places->setPlaceHidden(index, false);
        }
    });
    WinixExplorer::ContextMenu::mark(pinPlaces, "pin");
    return pinPlaces;
}


void addDirectoryMenuActions(QMenu &menu, QWidget &parent, KFilePlacesModel &places, const QUrl &url, const QString &label,
                             const QIcon &icon, bool drive)
{
    if (!ThisPc::addOpenTerminalAction(menu, parent, url)) {
        return;
    }
    addPlacesAction(menu, parent, places, url, label, icon, drive);
    const auto path = QFileInfo(url.toLocalFile()).canonicalFilePath();
    if (!path.isEmpty() && !path.endsWith(QLatin1String(".desktop"))) {
        addStartAction(menu, parent, QUrl::fromLocalFile(path), label, icon, drive);
    }
}
}

QAction *ThisPc::addPinToPlacesAction(QMenu &menu, QWidget &parent, KFilePlacesModel &places, const QUrl &url, const QString &label, const QIcon &icon)
{
    return addPlacesAction(menu, parent, places, url, label, icon, !icon.isNull());
}

QAction *ThisPc::addPinToStartAction(QMenu &menu, QWidget &parent, const QUrl &url, const QString &label, const QIcon &icon)
{
    if (!url.isValid() || url.isLocalFile() || url.host().isEmpty()) {
        return nullptr;
    }
    const auto safeUrl = url.adjusted(QUrl::RemovePassword);
    const auto artwork = icon.isNull() ? QIcon::fromTheme(QStringLiteral("network-drive"), QIcon::fromTheme(QStringLiteral("folder-network"))) : icon;
    return addStartAction(menu, parent, safeUrl, label, artwork, true);
}

void ThisPc::addFolderMenuActions(QMenu &menu, QWidget &parent, KFilePlacesModel &places, const QUrl &url, const QString &label)
{
    addDirectoryMenuActions(menu, parent, places, url, label, {}, false);
}

void ThisPc::addDriveMenuActions(QMenu &menu, QWidget &parent, KFilePlacesModel &places, const QUrl &url, const QString &label, const QIcon &icon)
{
    addDirectoryMenuActions(menu, parent, places, url, label, icon, true);
}

void ThisPc::addRegisteredVolumePins(QMenu &menu, QWidget &parent, KFilePlacesModel &places, const QUrl &url, const QString &label, const QIcon &icon)
{
    if (WinixExplorer::RegisteredVolumeUrl::id(url).isEmpty()) {
        return;
    }
    addPlacesAction(menu, parent, places, url, label, icon, true);
    addStartAction(menu, parent, url, label, icon, true);
}

QAction *ThisPc::addPartitionManagerAction(QMenu &menu, QWidget &parent)
{
    auto *action = createPartitionManagerAction(parent);
    if (action) {
        action->setParent(&menu);
        menu.addAction(action);
    }
    return action;
}

QAction *ThisPc::createPartitionManagerAction(QWidget &parent)
{
    return createApplicationAction(parent,
                                   KService::serviceByDesktopName(QStringLiteral("org.kde.partitionmanager")),
                                   QIcon::fromTheme(QStringLiteral("partitionmanager")),
                                   i18nc("@action:inmenu", "Open KDE Partition Manager"));
}

QAction *ThisPc::addPropertiesAction(QMenu &menu, QWidget &parent)
{
    auto *action = createPropertiesAction(parent);
    if (action) {
        action->setParent(&menu);
        menu.addAction(action);
    }
    return action;
}

QAction *ThisPc::createPropertiesAction(QWidget &parent)
{
    const auto desktops = qEnvironmentVariable("XDG_CURRENT_DESKTOP").split(QLatin1Char(':'));
    if (!desktops.contains(QStringLiteral("KDE"))) {
        return nullptr;
    }

    return createApplicationAction(parent,
                                   KService::serviceByDesktopName(QStringLiteral("kcm_about-distro")),
                                   QIcon::fromTheme(QStringLiteral("document-properties")),
                                   i18nc("@action:inmenu", "Properties"));
}

QAction *ThisPc::addThisPcStartAction(QMenu &menu, QWidget &parent, const QString &label, const QIcon &icon)
{
    // A virtual location needs a named application favorite that opens WinixExplorer.
    return addStartAction(menu, parent, QUrl(QStringLiteral("thispc:/")), label, icon, true);
}
