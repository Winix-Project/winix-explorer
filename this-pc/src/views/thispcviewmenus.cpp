// SPDX-License-Identifier: GPL-2.0-or-later
#include "thispcview.h"
#include "thispcmodel.h"
#include "thispcstorageactions.h"
#include "thispcmenuactions.h"
#include "driveletterdialog.h"
#include "networklocationactions.h"
#include "registeredvolumeproperties.h"
#include "unknownpartitionactions.h"
#include "plugins/thispcappearance.h"
#include "plugins/contextmenuplugin.h"
#include "plugins/registeredvolumeurl.h"
#include "storage/driveletters.h"
#include "storage/networklocations.h"
#include "storage/placesdeviceactions.h"
#include <KFilePlaceEditDialog>
#include <KFilePlacesModel>
#include <KMessageBox>
#include <KPropertiesDialog>
#include <KUrlRequester>
#include <QApplication>
#include <QContextMenuEvent>
#include <QDBusConnection>
#include <QMenu>
#include <QPointer>
#include <QPushButton>
#include <QScopeGuard>
#include <QScreen>
#include <Solid/StorageAccess>
#include <algorithm>
using namespace ThisPc;

void ThisPcView::contextMenuEvent(QContextMenuEvent *event)
{
    event->accept();
    showBackgroundContextMenu(event->globalPos());
}

void ThisPcView::addOrEditFolder(const QString &folderKey)
{
    const auto edit = m_folderSettings.beginEdit(folderKey);
    if (!edit) {
        return;
    }
    const bool editing = !folderKey.isEmpty();
    const auto &folder = edit->folder;
    const QUrl originalUrl = editing ? QUrl::fromLocalFile(folder.path) : QUrl();
    const QPointer<ThisPcView> page(this);
    const QPointer<KFilePlaceEditDialog> dialog(new KFilePlaceEditDialog(false, originalUrl, folder.name, folder.icon, !editing, true, 64, this));
    const auto cleanup = qScopeGuard([dialog] { delete dialog.data(); });
    // Set the preview from the bundled artwork while keeping the icon name in KDE's picker.
    if (auto *button = dialog->findChild<QPushButton *>(QStringLiteral("icon button"))) {
        if (folder.icon == FolderSettings::defaultIcon) {
            button->setIcon(m_presentation.icon(QStringLiteral("folder")));
        } else if (!folder.builtInIcon.isEmpty()) {
            button->setIcon(m_presentation.icon(folder.builtInIcon));
        }
    }
    if (auto *requester = dialog->findChild<KUrlRequester *>()) {
        requester->setMode(KFile::Directory | KFile::ExistingOnly | KFile::LocalOnly);
        requester->setStartDir(editing ? originalUrl : QUrl::fromLocalFile(QDir::homePath()));
    }

    while (page && dialog && dialog->exec() == QDialog::Accepted && page && dialog) {
        switch (m_folderSettings.save(*edit, dialog->url(), dialog->label(), dialog->icon())) {
        case FolderSettings::Result::InvalidPath:
            KMessageBox::error(this, i18nc("@info", "Choose an existing local folder for %1.", WinixExplorer::ThisPcAppearance::name()));
            continue;
        case FolderSettings::Result::Duplicate:
            KMessageBox::error(this, i18nc("@info", "This folder already has an entry in %1.", WinixExplorer::ThisPcAppearance::name()));
            continue;
        case FolderSettings::Result::Changed:
            Q_EMIT errorMessage(i18nc("@info", "This folder changed while the editor was open. Reopen Edit folder to see the current entry."));
            return;
        case FolderSettings::Result::SaveFailed:
            Q_EMIT errorMessage(i18nc("@info", "Could not save the folder in %1.", WinixExplorer::ThisPcAppearance::name()));
            return;
        case FolderSettings::Result::Saved:
            if (!QDBusConnection::sessionBus().isConnected()) {
                m_refreshTimer.start();
            }
            return;
        case FolderSettings::Result::Unchanged:
            return;
        }
    }
}

void ThisPcView::hideFolder(const QString &folderKey)
{
    const auto result = m_folderSettings.hide(folderKey);
    if (result == FolderSettings::Result::SaveFailed) {
        Q_EMIT errorMessage(i18nc("@info", "Could not save which folders are hidden in %1.", WinixExplorer::ThisPcAppearance::name()));
    } else if (result == FolderSettings::Result::Saved && !QDBusConnection::sessionBus().isConnected()) {
        m_refreshTimer.start();
    }
}

void ThisPcView::showEntryMenu(const QModelIndex &hit, const QPoint &globalPosition)
{
    const QModelIndex index = hit.siblingAtColumn(NameColumn);
    if (!index.parent().isValid()) {
        showBackgroundContextMenu(globalPosition, index.isValid() ? "B2" : "B1");
        return;
    }
    const QPersistentModelIndex entry(index);
    QMenu menu;
    auto *open = menu.addAction(i18nc("@action:inmenu", "Open"), this, [this, entry] {
        activate(entry, OpenTarget::CurrentTab);
    });
    auto *openTab = menu.addAction(i18nc("@action:inmenu", "Open in New Tab"), this, [this, entry] {
        activate(entry, OpenTarget::NewTab);
    });
    auto *openWindow = menu.addAction(i18nc("@action:inmenu", "Open in New Window"), this, [this, entry] {
        activate(entry, OpenTarget::NewWindow);
    });

    const auto kind = entryKind(index);
    const auto id = index.data(IdRole).toString();
    const auto letterId = index.data(DriveLetterIdRole).toString();
    const bool registeredVolume = kind == EntryKind::RegisteredVolume;
    const auto volume = registeredVolume ? RegisteredVolumes::instance().volume(id) : RegisteredVolumes::Volume{};
    const char *surface = "B6";
    switch (kind) {
    case EntryKind::Folder: surface = m_folderSettings.isAdded(id) ? "B4" : "B3"; break;
    case EntryKind::System: surface = "B5"; break;
    case EntryKind::Device: surface = index.parent() == m_model->section(Removable) ? "B7" : "B6"; break;
    case EntryKind::UnknownPartition: surface = "B8"; break;
    case EntryKind::RegisteredVolume: surface = "B9"; break;
    case EntryKind::NetworkShortcut: surface = "B10"; break;
    case EntryKind::NetworkDrive: surface = "B11"; break;
    }
    WinixExplorer::ContextMenu::mark(menu, surface);
    WinixExplorer::ContextMenu::mark(open, "open");
    WinixExplorer::ContextMenu::mark(openTab, "open tab");
    WinixExplorer::ContextMenu::mark(openWindow, "open window");
    if (registeredVolume) {
        menu.setDefaultAction(open);
        menu.setProperty(WinixExplorer::ContextMenu::variantProperty, volume.unlocked ? "unlocked" : "locked");
        if (!volume.unlocked) {
            open->setText(i18nc("@action:inmenu", "Unlock and Open…"));
            openTab->setText(i18nc("@action:inmenu", "Unlock and Open in New Tab…"));
            openWindow->setText(i18nc("@action:inmenu", "Unlock and Open in New Window…"));
            WinixExplorer::ContextMenu::mark(open, "unlock and open");
            WinixExplorer::ContextMenu::mark(openTab, "unlock and open tab");
            WinixExplorer::ContextMenu::mark(openWindow, "unlock and open window");
        }
    }
    if (registeredVolume) {
        if (volume.unlocked) {
            ThisPc::addOpenTerminalAction(menu, *this, volume.mountUrl);
        }
        ThisPc::addRegisteredVolumePins(menu, *this, *m_storageActions->places(), WinixExplorer::RegisteredVolumeUrl::url(id),
                                       entry.data().toString(), entry.data(Qt::DecorationRole).value<QIcon>());
    } else if (kind == EntryKind::System || kind == EntryKind::Device) {
        menu.addSeparator();
        ThisPc::addDriveMenuActions(menu, *this, *m_storageActions->places(), propertiesUrl(entry), entry.data().toString(),
                                   entry.data(Qt::DecorationRole).value<QIcon>());
    }
    QAction *networkProperties = nullptr;
    if (kind == EntryKind::NetworkDrive || kind == EntryKind::NetworkShortcut) {
        menu.setToolTipsVisible(true);
        if (kind == EntryKind::NetworkShortcut) {
            networkProperties = ThisPc::addNetworkShortcutActions(menu, *this, *m_storageActions->places(), id, entry.data(Qt::DecorationRole).value<QIcon>());
        } else {
            networkProperties = ThisPc::addNetworkDriveActions(menu, *this, *m_storageActions->places(), id, entry.data(Qt::DecorationRole).value<QIcon>());
        }
        addNetworkActions(menu, kind, id, {open, openTab, openWindow});
    }

    const auto deviceActionsIndex = index.data(DeviceActionsRole).value<QPersistentModelIndex>();
    const auto place = deviceActionsIndex.isValid() ? deviceActionsIndex : index.data(DeviceRole).value<QPersistentModelIndex>();
    PlacesDeviceActions deviceActions;
    auto *places = m_storageActions->places();
    if (place.isValid() && place.model() == places) {
        deviceActions = placesDeviceActions(*places, place, menu);
        if (deviceActions.eject || deviceActions.mount || deviceActions.teardown || deviceActions.partition) {
            menu.addSeparator();
            for (auto *action : {deviceActions.eject, deviceActions.mount, deviceActions.teardown, deviceActions.partition}) {
                // B9 has no formatting/partition-editing command, including after unlock.
                if (registeredVolume && action == deviceActions.partition) {
                    continue;
                }
                // System volumes have no formatting command or unavailable device operations.
                if (action && (kind != EntryKind::System || (action != deviceActions.partition && action->isEnabled()))) {
                    WinixExplorer::ContextMenu::mark(action, action == deviceActions.eject ? "eject"
                        : action == deviceActions.mount ? "mount" : action == deviceActions.teardown ? "teardown" : "partition");
                    action->setIcon({});
                    menu.addAction(action);
                }
            }
        }
    }

    if (kind == EntryKind::UnknownPartition) {
        ThisPc::addUnknownPartitionActions(menu, *this, id, letterId, [this](const QString &message) {
            Q_EMIT errorMessage(message);
        });
    } else {
        if (auto *changeLetter = DriveLetterDialog::addAction(menu, *this, letterId, [this](const QString &message) {
                Q_EMIT errorMessage(message);
            })) {
            menu.insertSeparator(changeLetter);
        }
    }

    if (registeredVolume && volume.unlocked) {
        menu.addSeparator();
        auto *lock = menu.addAction(i18nc("@action:inmenu", "Lock Volume"), this, [id] {
            RegisteredVolumes::instance().lock(id);
        });
        lock->setEnabled(!volume.busy);
        WinixExplorer::ContextMenu::mark(lock, "lock volume");
    }

    if (kind == EntryKind::Folder) {
        menu.addSeparator();
        ThisPc::addFolderMenuActions(menu, *this, *places, entry.data(UrlRole).toUrl(), entry.data().toString());
        menu.addSeparator();
        auto *edit = menu.addAction(i18nc("@action:inmenu Edit a folder in This PC", "Edit folder"), this, [this, id] {
            addOrEditFolder(id);
        });
        edit->setEnabled(m_folderSettings.canEdit(id));
        auto *hide = menu.addAction(i18nc("@action:inmenu Hide a folder from This PC", "Hide"), this, [this, id] {
            hideFolder(id);
        });
        hide->setEnabled(m_folderSettings.canHide(id));
    }

    if (registeredVolume) {
        menu.addSeparator();
        menu.addAction(i18nc("@action:inmenu File", "Properties"), this, [this, id, entry] {
            ThisPc::showRegisteredVolumeProperties(*this, RegisteredVolumes::instance().volume(id), entry.data().toString(),
                                                   entry.data(Qt::DecorationRole).value<QIcon>());
        });
    } else if (networkProperties) {
        menu.removeAction(networkProperties);
        menu.addSeparator();
        menu.addAction(networkProperties);
    } else if (kind != EntryKind::UnknownPartition && propertiesUrl(entry).isLocalFile()) {
        menu.addSeparator();
        menu.addAction(i18nc("@action:inmenu File", "Properties"), this, [this, entry] {
            const QUrl url = propertiesUrl(entry);
            if (url.isLocalFile()) {
                KPropertiesDialog::showDialog(url, this);
            }
        });
    }
    const QPointer<ThisPcView> page(this);
    auto *selected = WinixExplorer::ContextMenu::exec(menu, globalPosition);
    if (!page || !selected || !place.isValid() || place.model() != m_storageActions->places()) {
        return;
    }
    if (selected == deviceActions.mount && places->setupNeeded(place)) {
        places->requestSetup(place);
    } else if (selected == deviceActions.teardown) {
        Q_EMIT storageTeardownRequested(place);
    } else if (selected == deviceActions.eject) {
        places->requestEject(place);
    }
}

void ThisPcView::addNetworkActions(QMenu &menu, EntryKind kind, const QString &id, std::initializer_list<QAction *> openActions)
{
    auto &network = NetworkLocations::instance();
    if (kind == EntryKind::NetworkDrive) {
        const auto drive = network.drive(id);
        const auto connectAction = network.connectAction(drive);
        const bool disconnect = network.canDisconnect(drive);
        const bool canOpen = connectAction != NetworkLocations::Action::None || network.state(drive) == NetworkLocations::State::Mounted;
        for (auto *action : openActions) {
            action->setEnabled(canOpen);
        }
        if (connectAction != NetworkLocations::Action::None || disconnect) {
            menu.addSeparator();
        }
        if (connectAction != NetworkLocations::Action::None) {
            const auto label = connectAction == NetworkLocations::Action::Connect ? i18nc("@action:inmenu network drive", "Connect")
                                                                                  : i18nc("@action:inmenu network drive", "Reconnect");
            auto *connect = menu.addAction(label, this, [this, id, connectAction] {
                m_storageActions->operateNetworkDrive(id, connectAction);
            });
            WinixExplorer::ContextMenu::mark(connect, connectAction == NetworkLocations::Action::Connect ? "connect" : "reconnect");
        }
        if (disconnect) {
            auto *action = menu.addAction(i18nc("@action:inmenu network drive", "Disconnect"), this, [this, id] {
                m_storageActions->operateNetworkDrive(id, NetworkLocations::Action::Disconnect);
            });
            WinixExplorer::ContextMenu::mark(action, "disconnect");
            action->setToolTip(drive.saved ? i18nc("@info:tooltip", "Disconnect this drive and remove its saved connection. Files on the server are kept.")
                                          : i18nc("@info:tooltip", "Unmount this network drive. Files on the server are kept."));
        }
        if (network.state(drive) == NetworkLocations::State::Mounted) {
            network.probe(drive);
        }
    } else {
        const bool disconnect = network.canDisconnectShortcut(id);
        const bool reconnect = network.shortcutUnavailable(id);
        if (disconnect || reconnect) {
            menu.addSeparator();
        }
        if (reconnect) {
            auto *action = menu.addAction(i18nc("@action:inmenu network drive", "Reconnect"), this, [id] {
                NetworkLocations::instance().probeShortcut(id, true);
            });
            WinixExplorer::ContextMenu::mark(action, "reconnect");
        }
        if (disconnect) {
            auto *action = menu.addAction(i18nc("@action:inmenu network drive", "Disconnect"), this, [this, id] {
                const auto error = NetworkLocations::instance().disconnectShortcut(id);
                if (!error.isEmpty()) {
                    Q_EMIT errorMessage(error);
                }
            });
            WinixExplorer::ContextMenu::mark(action, "disconnect");
            action->setToolTip(i18nc("@info:tooltip", "Remove this saved network shortcut. Files on the server are kept."));
        }
        network.probeShortcut(id);
    }
}

QUrl ThisPcView::propertiesUrl(const QModelIndex &entry) const
{
    if (!entry.isValid()) {
        return {};
    }
    if (entryKind(entry) == EntryKind::NetworkDrive) {
        const auto &network = NetworkLocations::instance();
        const auto drive = network.drive(entry.data(IdRole).toString());
        return network.state(drive) == NetworkLocations::State::Mounted ? QUrl::fromLocalFile(drive.path) : QUrl();
    }
    const auto device = entry.data(DeviceRole).value<QPersistentModelIndex>();
    if (!device.isValid()) {
        return entry.data(UrlRole).toUrl();
    }
    const auto *places = m_storageActions->places();
    if (device.model() != places) {
        return {};
    }
    const auto *access = places->deviceForIndex(device).as<Solid::StorageAccess>();
    return access && access->isAccessible() ? places->url(device) : QUrl();
}

void ThisPcView::showBackgroundContextMenu(const QPoint &globalPosition, const char *surface)
{
    auto &letters = DriveLetters::instance();
    QMenu menu;
    WinixExplorer::ContextMenu::mark(menu, surface);
    auto *view = menu.addMenu(i18nc("@title:menu", "View"));
    WinixExplorer::ContextMenu::mark(view->menuAction(), "view");
    menu.addAction(findChild<QAction *>(QStringLiteral("thispc_refresh")));
    menu.addSeparator();
    menu.addAction(findChild<QAction *>(QStringLiteral("thispc_add_folder")));
    if (m_presentation.hasNetworkWizard()) {
        menu.addAction(findChild<QAction *>(QStringLiteral("thispc_add_network_location")));
    }
    menu.addAction(findChild<QAction *>(QStringLiteral("thispc_add_encrypted_container")));
    if (!manualEncryptedDevices().isEmpty()) {
        menu.addAction(m_addEncryptedDriveAction);
    }
    menu.addSeparator();
    if (auto *partitionManager = ThisPc::addPartitionManagerAction(menu, *this)) {
        partitionManager->setIconVisibleInMenu(false);
    }
    if (auto *properties = ThisPc::addPropertiesAction(menu, *this)) {
        properties->setIconVisibleInMenu(false);
    }
    auto *showLetters = view->addAction(i18nc("@option:check", "Show Drive Letters"));
    auto *showDevices = view->addAction(i18nc("@option:check", "Show Linux Device Names"));
    showLetters->setCheckable(true);
    showLetters->setChecked(letters.showLetters());
    showDevices->setCheckable(true);
    showDevices->setChecked(letters.showDeviceNames());
    connect(showLetters, &QAction::triggered, this, [&letters](bool checked) {
        letters.setDisplayOptions(checked, letters.showDeviceNames());
    });
    connect(showDevices, &QAction::triggered, this, [&letters](bool checked) {
        letters.setDisplayOptions(letters.showLetters(), checked);
    });
    constexpr int backgroundMenuPadding = 16;
    const int width = menu.sizeHint().width() + backgroundMenuPadding;
    const auto *screen = QApplication::screenAt(globalPosition);
    menu.setMinimumWidth(screen ? std::min(width, screen->availableGeometry().width()) : width);
    WinixExplorer::ContextMenu::exec(menu, globalPosition);
}

