/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef THISPCVIEW_H
#define THISPCVIEW_H

#include "plugins/thispcplugin.h"
#include "storage/foldersettings.h"
#include "storage/registeredvolumes.h"

#include <QPersistentModelIndex>
#include <QSet>
#include <QSharedPointer>
#include <QTimer>
#include <QWidget>

#include <initializer_list>

class KConfigWatcher;
class KFilePlacesModel;
class QContextMenuEvent;
class QAction;
class QLabel;
class QMenu;
class QListView;
class QScrollArea;
class QStackedLayout;
namespace ThisPc
{
enum class EntryKind;
class Model;
class StorageActions;
}
class QTreeView;

namespace KIO
{
class FileSystemFreeSpaceJob;
}

class ThisPcView : public WinixExplorer::LocationPage
{
    Q_OBJECT

public:
    ThisPcView(KFilePlacesModel *places, PlacesModelFactory createPlacesModel, const Presentation &presentation, QWidget *parent);

    Mode mode() const override;
    void setMode(Mode mode) override;
    int zoomLevel() const override;
    void setZoomLevel(int level) override;
    int defaultZoomLevel() const override;
    Qt::SortOrder sortOrder() const override;
    void setSortOrder(Qt::SortOrder order) override;
    void refresh() override;
    Q_INVOKABLE void openRegisteredVolumeLocation(const QUrl &location);

Q_SIGNALS:
    void activated();
    void openRequested(const QUrl &url, OpenTarget target);
    void storageTeardownRequested(const QModelIndex &place);
    void zoomRequested(int steps);
    void errorMessage(const QString &message);

protected:
    void contextMenuEvent(QContextMenuEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    struct SpaceRequest {
        QPersistentModelIndex index;
        QUrl url;
        QString status;
        KIO::FileSystemFreeSpaceJob *job;
    };

    void updateLayout();
    void updateSpace();
    void updateSpace(std::initializer_list<const QListView *> views);
    bool canReadSpace(const QModelIndex &index) const;
    bool spaceRequestIsCurrent(const SpaceRequest &request) const;
    void updateFolderEntries();
    void updateNetworkEntries(bool updatePage);
    void createComputerActions();
    void updateAppearance();
    void addOrEditFolder(const QString &folderKey);
    void hideFolder(const QString &folderKey);
    void showEntryMenu(const QModelIndex &index, const QPoint &globalPosition);
    void addNetworkActions(QMenu &menu, ThisPc::EntryKind kind, const QString &id, std::initializer_list<QAction *> openActions);
    QUrl propertiesUrl(const QModelIndex &entry) const;
    void showBackgroundContextMenu(const QPoint &globalPosition, const char *surface = "B1");
    void activate(const QModelIndex &index, OpenTarget target);
    void openEncrypted(const QString &id, bool unknown, const QString &name, OpenTarget target);
    QList<RegisteredVolumes::Candidate> manualEncryptedDevices() const;
    void registerEncryptedVolume(bool device);

    const Presentation m_presentation;
    const FolderSettings m_folderSettings;
    ThisPc::StorageActions *const m_storageActions;
    ThisPc::Model *const m_model;
    bool m_entriesLoaded = false;
    bool m_openingRegisteredLocation = false;
    QStackedLayout *const m_layout;
    QScrollArea *const m_scroll;
    QListView *const m_folders;
    QListView *const m_drives;
    QListView *const m_removableDevices;
    QListView *const m_networkLocations;
    QTreeView *const m_details;
    const QSharedPointer<KConfigWatcher> m_configWatcher;
    QLabel *m_foldersHeading = nullptr;
    QLabel *m_drivesHeading = nullptr;
    QLabel *m_removableDevicesHeading = nullptr;
    QLabel *m_networkLocationsHeading = nullptr;
    Mode m_mode = IconsView;
    int m_zoomLevel = 0;
    Qt::SortOrder m_sortOrder = Qt::AscendingOrder;
    int m_wheelDelta = 0;
    QTimer m_refreshTimer;
    QTimer m_networkTimer;
    QTimer m_spaceTimer;
    QList<SpaceRequest> m_spaceJobs;
    QSet<QString> m_displayedStorageDevices;
    QAction *m_addEncryptedDriveAction = nullptr;
};

#endif
