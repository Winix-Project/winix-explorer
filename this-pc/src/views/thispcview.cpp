#include "plugins/experiencecolors.h"
/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "thispcview.h"
#include "thispcitemdelegate.h"
#include "plugins/thispcappearance.h"

#include "storage/driveletters.h"
#include "storage/networklocations.h"
#include "thispcmenuactions.h"
#include "thispcmodel.h"
#include "thispcstorageactions.h"

#include <KConfigGroup>
#include <KConfigWatcher>
#include <KIO/FileSystemFreeSpaceJob>
#include <KSharedConfig>

#include <QAbstractItemView>
#include <QApplication>
#include <QDBusConnection>
#include <QDir>
#include <QFileInfo>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QLabel>
#include <QListView>
#include <QMouseEvent>
#include <QPointer>
#include <QScrollArea>
#include <QSet>
#include <QStackedLayout>
#include <QTreeView>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <Solid/Device>
#include <Solid/StorageAccess>

#include <algorithm>
#include <array>
#include <utility>

using WinixExplorer::LocationPage;
using namespace ThisPc;

namespace
{
KConfigGroup settings()
{
    return KSharedConfig::openConfig()->group(QStringLiteral("This PC"));
}

QString zoomKey(LocationPage::Mode mode)
{
    switch (mode) {
    case LocationPage::IconsView:
        return QStringLiteral("IconsZoom");
    case LocationPage::CompactView:
        return QStringLiteral("CompactZoom");
    case LocationPage::DetailsView:
        return QStringLiteral("DetailsZoom");
    case LocationPage::ExplorerDetailsView:
        return QStringLiteral("ExplorerDetailsZoom");
    case LocationPage::TilesView:
        return QStringLiteral("TilesZoom");
    case LocationPage::ContentView:
        return QStringLiteral("ContentZoom");
    }
    Q_UNREACHABLE();
}


}

ThisPcView::ThisPcView(KFilePlacesModel *places, PlacesModelFactory createPlacesModel, const Presentation &presentation, QWidget *parent)
    : LocationPage(parent)
    , m_presentation(presentation)
    , m_folderSettings(KSharedConfig::openConfig())
    , m_storageActions(new ThisPc::StorageActions(places, createPlacesModel, NetworkLocations::instance(),
                                                  RegisteredVolumes::instance(), this))
    , m_model(new ThisPc::Model(font(), this))
    , m_layout(new QStackedLayout)
    , m_scroll(new QScrollArea(this))
    , m_folders(new QListView)
    , m_drives(new QListView)
    , m_removableDevices(new QListView)
    , m_networkLocations(new QListView)
    , m_details(new QTreeView(this))
    , m_configWatcher(KConfigWatcher::create(KSharedConfig::openConfig()))
{
    setObjectName(QStringLiteral("thisPcView"));
    setAccessibleName(WinixExplorer::ThisPcAppearance::name());
    m_folders->setObjectName(QStringLiteral("thisPcFolders"));
    m_drives->setObjectName(QStringLiteral("thisPcDrives"));
    m_removableDevices->setObjectName(QStringLiteral("thisPcRemovableDevices"));
    m_networkLocations->setObjectName(QStringLiteral("thisPcNetworkLocations"));
    m_details->setObjectName(QStringLiteral("thisPcDetails"));

    m_mode = LocationPage::Mode(qBound(int(LocationPage::IconsView), settings().readEntry("ViewMode", int(LocationPage::IconsView)), int(LocationPage::ContentView)));
    m_zoomLevel = qBound(m_presentation.minimumZoom, settings().readEntry(zoomKey(m_mode), defaultZoomLevel()), m_presentation.maximumZoom);
    m_sortOrder = settings().readEntry("Descending", false) ? Qt::DescendingOrder : Qt::AscendingOrder;
    m_model->setSortOrder(m_sortOrder);

    auto *pageLayout = new QVBoxLayout(this);
    pageLayout->setContentsMargins(0, 0, 0, 0);
    pageLayout->addLayout(m_layout, 1);

    auto *body = new QWidget;
    auto *bodyLayout = new QVBoxLayout(body);
    const auto addSection = [body, bodyLayout](QListView *view, const QString &text) {
        auto *heading = new QLabel(text, body);
        QFont font = heading->font();
        font.setBold(true);
        heading->setFont(font);
        view->setAccessibleName(text);
        bodyLayout->addWidget(heading);
        bodyLayout->addWidget(view);
        return heading;
    };

    m_foldersHeading = addSection(m_folders, i18nc("@title:group personal folders", "Folders"));
    m_drivesHeading = addSection(m_drives, i18nc("@title:group storage", "Devices and Drives"));
    m_removableDevicesHeading = addSection(m_removableDevices, i18nc("@title:group removable storage and portable devices", "Removable Devices"));
    m_networkLocationsHeading = addSection(m_networkLocations, i18nc("@title:group saved remote folders", "Network locations"));
    bodyLayout->addStretch();
    body->setBackgroundRole(QPalette::Base);
    body->setAutoFillBackground(true);
    body->installEventFilter(this);
    m_scroll->setWidget(body);
    constexpr int extraMargin = 8;
    bodyLayout->setContentsMargins(bodyLayout->contentsMargins() + QMargins(extraMargin, extraMargin, extraMargin, 0));
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    // Paint the scrollbar gutter with the same background as the content.
    m_scroll->setBackgroundRole(QPalette::Base);
    m_scroll->setAutoFillBackground(true);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->viewport()->installEventFilter(this);
    m_layout->addWidget(m_scroll);
    m_layout->addWidget(m_details);

    for (auto *view : {m_folders, m_drives, m_removableDevices, m_networkLocations}) {
        view->setViewMode(QListView::IconMode);
        view->setMovement(QListView::Static);
        view->setResizeMode(QListView::Adjust);
        view->setFrameShape(QFrame::NoFrame);
        view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        view->setItemDelegate(new EntryDelegate(view, true));
    }

    m_details->setFrameShape(QFrame::NoFrame);
    m_details->setRootIsDecorated(false);
    m_details->setItemsExpandable(false);
    m_details->setAllColumnsShowFocus(true);
    m_details->setItemDelegate(new EntryDelegate(m_details, false));

    const std::array<QAbstractItemView *, 5> views{m_folders, m_drives, m_removableDevices, m_networkLocations, m_details};
    for (auto *view : views) {
        view->setModel(m_model);
        view->setSelectionMode(QAbstractItemView::SingleSelection);
        view->setEditTriggers(QAbstractItemView::NoEditTriggers);
        view->setDragDropMode(QAbstractItemView::NoDragDrop);
        view->setContextMenuPolicy(Qt::CustomContextMenu);
        view->installEventFilter(this);
        view->viewport()->installEventFilter(this);
        connect(view, &QAbstractItemView::activated, this, [this](const QModelIndex &index) {
            activate(index, OpenTarget::CurrentTab);
        });
        connect(view, &QWidget::customContextMenuRequested, this, [this, view](const QPoint &position) {
            showEntryMenu(view->indexAt(position), view->viewport()->mapToGlobal(position));
        });
    }

    m_folders->setRootIndex(m_model->section(Folders));
    m_drives->setRootIndex(m_model->section(Drives));
    m_removableDevices->setRootIndex(m_model->section(Removable));
    m_networkLocations->setRootIndex(m_model->section(Network));
    for (int row = 0; row < m_model->rowCount(); ++row) {
        m_details->setFirstColumnSpanned(row, {}, true);
    }
    m_details->header()->setSectionResizeMode(NameColumn, QHeaderView::Stretch);
    for (int column = TotalColumn; column <= AvailableColumn; ++column) {
        m_details->header()->setSectionResizeMode(column, QHeaderView::ResizeToContents);
    }
    m_details->header()->setSectionResizeMode(UsageColumn, QHeaderView::Interactive);
    m_details->setColumnWidth(UsageColumn, 90);
    m_details->header()->setSectionResizeMode(EncryptionColumn, QHeaderView::ResizeToContents);

    m_refreshTimer.setSingleShot(true);
    connect(&m_refreshTimer, &QTimer::timeout, this, &ThisPcView::refresh);
    connect(m_configWatcher.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &group) {
        if (group.name() == QLatin1String("This PC")) {
            updateAppearance();
        }
        if (FolderSettings::isFolderGroup(group.name()) && isVisible()) {
            updateFolderEntries();
            updateLayout();
        }
    });
    connect(&DriveLetters::instance(), &DriveLetters::changed, this, [this] {
        if (isVisible()) {
            m_refreshTimer.start();
        }
    });
    m_networkTimer.setSingleShot(true);
    connect(&m_networkTimer, &QTimer::timeout, this, [this] { updateNetworkEntries(true); });
    const auto refreshNetworkLocations = [this] {
        if (isVisible()) {
            m_networkTimer.start();
        }
    };
    auto &networkLocations = NetworkLocations::instance();
    connect(&networkLocations, &NetworkLocations::changed, this, refreshNetworkLocations);
    connect(&networkLocations, &NetworkLocations::mountsChanged, this, refreshNetworkLocations);
    connect(&networkLocations, &NetworkLocations::driveStateChanged, this, refreshNetworkLocations);
    connect(&networkLocations, &NetworkLocations::spaceChanged, this, [this, &networkLocations](const QString &path) {
        if (!isVisible()) {
            return;
        }
        const auto root = m_networkLocations->rootIndex();
        for (int row = 0; row < m_model->rowCount(root); ++row) {
            const auto index = m_model->index(row, NameColumn, root);
            if (entryKind(index) == EntryKind::NetworkDrive && index.data(UrlRole).toUrl().toLocalFile() == path) {
                const auto drive = networkLocations.drive(index.data(DriveLetterIdRole).toString());
                const auto space = networkLocations.space(drive);
                m_model->setSpace(index, space.total, space.available);
            }
        }
    });
    m_spaceTimer.setInterval(30000);
    connect(&m_spaceTimer, &QTimer::timeout, this, [this] { updateSpace(); });

    connect(m_storageActions, &StorageActions::devicesChanged, this, [this] {
        if (isVisible()) {
            m_refreshTimer.start();
        }
    });
    connect(m_storageActions, &StorageActions::openRequested, this, [this](const QUrl &url, OpenTarget target) {
        if (isVisible()) {
            Q_EMIT openRequested(url, target);
        }
    });
    connect(m_storageActions, &StorageActions::errorMessage, this, [this](const QString &error, bool initiatedHere) {
        if (initiatedHere || (isVisible() && window()->isActiveWindow())) {
            Q_EMIT errorMessage(error);
        }
    });
    createComputerActions();
}

void ThisPcView::updateAppearance()
{
    const auto name = WinixExplorer::ThisPcAppearance::name();
    setAccessibleName(name);
    if (auto *action = findChild<QAction *>(QStringLiteral("thispc_add_folder"))) {
        action->setToolTip(i18nc("@info:tooltip", "Add an existing local folder to %1", name));
    }
    if (auto *action = findChild<QAction *>(QStringLiteral("thispc_add_encrypted_container"))) {
        action->setToolTip(i18nc("@info:tooltip", "Add an existing encrypted container file to %1", name));
    }
    if (m_addEncryptedDriveAction && m_addEncryptedDriveAction->isEnabled()) {
        m_addEncryptedDriveAction->setToolTip(i18nc("@info:tooltip", "Add an existing encrypted drive or partition to %1", name));
    }
}

void ThisPcView::createComputerActions()
{
    const auto add = [this](const char *id, const QString &text, const QString &tooltip, auto callback) {
        auto *action = new QAction(text, this);
        action->setObjectName(QString::fromLatin1(id));
        action->setToolTip(tooltip);
        connect(action, &QAction::triggered, this, callback);
        addAction(action);
        return action;
    };
    add("thispc_add_folder", i18nc("@action:inmenu", "Add Folder"),
        i18nc("@info:tooltip", "Add an existing local folder to %1", WinixExplorer::ThisPcAppearance::name()), [this] { addOrEditFolder({}); });

    const bool networkWizard = m_presentation.hasNetworkWizard();
    auto *network = add("thispc_add_network_location", i18nc("@action:inmenu", "Add Network Location"),
                       networkWizard ? i18nc("@info:tooltip", "Add a network location using the network wizard")
                                     : i18nc("@info:tooltip", "Install KNetAttach to add network locations"),
                       [this] {
                           if (m_presentation.hasNetworkWizard()) {
                               m_presentation.openNetworkWizard(*this);
                           }
                       });
    network->setEnabled(networkWizard);
    add("thispc_add_encrypted_container", i18nc("@action:inmenu", "Add Encrypted Container File"),
        i18nc("@info:tooltip", "Add an existing encrypted container file to %1", WinixExplorer::ThisPcAppearance::name()), [this] { registerEncryptedVolume(false); });
    m_addEncryptedDriveAction = add("thispc_add_encrypted_drive", i18nc("@action:inmenu", "Add Encrypted Drive or Partition"),
                                   {}, [this] { registerEncryptedVolume(true); });
    m_addEncryptedDriveAction->setEnabled(false);

    const auto addSystem = [this](QAction *action, const char *id, const QString &text, const QString &tooltip, const QString &unavailable) {
        if (!action) {
            action = new QAction(text, this);
            action->setEnabled(false);
        }
        action->setObjectName(QString::fromLatin1(id));
        action->setToolTip(action->isEnabled() ? tooltip : unavailable);
        addAction(action);
    };
    addSystem(ThisPc::createPropertiesAction(*this), "thispc_properties", i18nc("@action:inmenu", "Properties"),
              i18nc("@info:tooltip", "Show computer properties and system information"),
              i18nc("@info:tooltip", "System information is unavailable in this desktop installation"));
    addSystem(ThisPc::createPartitionManagerAction(*this), "thispc_manage_disks", i18nc("@action:inmenu", "Open KDE Partition Manager"),
              i18nc("@info:tooltip", "Open KDE Partition Manager to manage disks and partitions"),
              i18nc("@info:tooltip", "Install KDE Partition Manager to manage disks and partitions"));
    add("thispc_refresh", i18nc("@action:inmenu", "Refresh"),
        i18nc("@info:tooltip", "Refresh devices, network locations and connection status"), [this] {
            NetworkLocations::instance().reloadConfiguration();
            refresh();
        });
}

LocationPage::Mode ThisPcView::mode() const
{
    return m_mode;
}

void ThisPcView::setMode(LocationPage::Mode mode)
{
    if (mode < LocationPage::IconsView || mode > LocationPage::ContentView) {
        return;
    }
    m_mode = mode;
    m_zoomLevel = qBound(m_presentation.minimumZoom, settings().readEntry(zoomKey(mode), defaultZoomLevel()), m_presentation.maximumZoom);
    auto group = settings();
    group.writeEntry("ViewMode", int(mode));
    group.sync();
    updateLayout();
    setFocus();
}

int ThisPcView::zoomLevel() const
{
    return m_zoomLevel;
}

void ThisPcView::setZoomLevel(int level)
{
    m_zoomLevel = qBound(m_presentation.minimumZoom, level, m_presentation.maximumZoom);
    auto group = settings();
    group.writeEntry(zoomKey(m_mode), m_zoomLevel);
    group.sync();
    updateLayout();
}

int ThisPcView::defaultZoomLevel() const
{
    const int size = m_mode == LocationPage::IconsView || m_mode == LocationPage::TilesView || m_mode == LocationPage::ContentView ? 48 : 22;
    return m_presentation.zoomLevel(QSize(size, size));
}

Qt::SortOrder ThisPcView::sortOrder() const
{
    return m_sortOrder;
}

void ThisPcView::setSortOrder(Qt::SortOrder order)
{
    m_sortOrder = order;
    auto group = settings();
    group.writeEntry("Descending", order == Qt::DescendingOrder);
    group.sync();
    m_model->setSortOrder(order);
}

void ThisPcView::refresh()
{
    const bool wasVisible = isVisible();
    const QPointer<ThisPcView> page(this);
    m_storageActions->refreshDevices();
    if (!page || (wasVisible && !isVisible())) {
        return;
    }

    const auto &letters = DriveLetters::instance();
    auto storage = storageEntries(m_storageActions->places(), letters, RegisteredVolumes::instance(), m_presentation);
    m_displayedStorageDevices = std::move(storage.displayedDevices);
    const bool canAddDrive = !manualEncryptedDevices().isEmpty();
    m_addEncryptedDriveAction->setEnabled(canAddDrive);
    m_addEncryptedDriveAction->setToolTip(canAddDrive
        ? i18nc("@info:tooltip", "Add an existing encrypted drive or partition to %1", WinixExplorer::ThisPcAppearance::name())
        : i18nc("@info:tooltip", "No additional drives or partitions are available to add"));

    const bool firstLoad = !m_entriesLoaded;
    m_entriesLoaded = true;
    updateFolderEntries();
    m_model->setEntries(Drives, storage.drives, letters);
    m_model->setEntries(Removable, storage.removable, letters);
    m_networkTimer.stop();
    updateNetworkEntries(false);
    for (int row = Drives; row <= Removable; ++row) {
        m_details->setRowHidden(row, {}, m_model->rowCount(m_model->index(row, NameColumn)) == 0);
        m_details->expand(m_model->index(row, NameColumn));
    }

    if (firstLoad) {
        // Open without focusing the first row automatically.
        for (auto *view : std::array<QAbstractItemView *, 5>{m_folders, m_drives, m_removableDevices, m_networkLocations, m_details}) {
            view->setCurrentIndex({});
        }
    }
    updateLayout();
    updateSpace();
}

void ThisPcView::updateFolderEntries()
{
    m_model->setEntries(Folders, folderEntries(m_folderSettings, m_presentation), DriveLetters::instance());
    m_details->setRowHidden(Folders, {}, m_model->rowCount(m_model->section(Folders)) == 0);
    m_details->expand(m_model->section(Folders));
}

void ThisPcView::updateNetworkEntries(bool updatePage)
{
    m_model->setEntries(Network, networkEntries(NetworkLocations::instance(), m_presentation), DriveLetters::instance());
    m_details->setRowHidden(Network, {}, m_model->rowCount(m_model->section(Network)) == 0);
    m_details->expand(m_model->section(Network));
    if (updatePage) {
        updateLayout();
        updateSpace({m_networkLocations});
    }
}

void ThisPcView::updateLayout()
{
    const int icon = m_presentation.iconSize(m_zoomLevel);
    const QSize iconSize(icon, icon);
    const bool explorerDetails = m_mode == LocationPage::ExplorerDetailsView;
    const bool details = m_mode == LocationPage::DetailsView || explorerDetails;
    const bool tiles = m_mode == LocationPage::TilesView;
    const bool content = m_mode == LocationPage::ContentView;
    static_cast<EntryDelegate *>(m_details->itemDelegate())->setMode(m_mode);
    m_details->header()->setStyleSheet(explorerDetails
        ? QStringLiteral("QHeaderView::section { background: palette(base); border: none; border-right: 1px solid palette(midlight); padding: 4px 8px; }")
        : QString());
    m_layout->setCurrentWidget(details ? static_cast<QWidget *>(m_details) : m_scroll);
    m_details->setIconSize(iconSize);
    m_details->setIndentation(explorerDetails ? 0 : m_details->style()->pixelMetric(QStyle::PM_TreeViewIndentation, nullptr, m_details));
    m_details->doItemsLayout();

    const bool compact = m_mode == LocationPage::CompactView;
    const QMargins margins = m_scroll->widget()->layout()->contentsMargins();
    const int available = std::max(1, m_scroll->viewport()->width() - margins.left() - margins.right());
    const std::pair<QListView *, QLabel *> sections[] = {
        {m_folders, m_foldersHeading},
        {m_drives, m_drivesHeading},
        {m_removableDevices, m_removableDevicesHeading},
        {m_networkLocations, m_networkLocationsHeading},
    };
    for (const auto &[view, heading] : sections) {
        const bool devices = view != m_folders;
        const int count = m_model->rowCount(view->rootIndex());
        static_cast<EntryDelegate *>(view->itemDelegate())->setMode(m_mode);
        const int idealWidth = tiles ? std::max(280, icon + 220) : icon + (compact ? (devices ? 158 : 110) : (devices ? 188 : 126));
        const int columns = content ? 1 : std::max(1, available / idealWidth);
        // QListView wraps a cell whose end exceeds the inclusive right edge.
        const int gridWidth = columns == 1 ? available : (available - 1) / columns;
        const int driveHeight = 2 * fontMetrics().height() + usageBarHeight + 2 * usageBarSpacing + 8;
        const int textHeight = content ? 3 * fontMetrics().height() + usageBarHeight + 2 * usageBarSpacing + 12
                                      : (tiles || devices ? driveHeight : fontMetrics().height() + 10);
        const int height = std::max(icon + (compact ? 8 : 14), textHeight);
        view->setIconSize(iconSize);
        view->setGridSize(QSize(gridWidth, height));
        view->setFixedHeight(((count + columns - 1) / columns) * height);
        view->setVisible(!details && count > 0);
        heading->setVisible(!details && count > 0);
    }
    QWidget *focus = m_model->rowCount(m_folders->rootIndex()) > 0 ? m_folders : m_drives;
    setFocusProxy(details ? m_details : focus);
}

void ThisPcView::updateSpace()
{
    updateSpace({m_drives, m_removableDevices, m_networkLocations});
}

void ThisPcView::updateSpace(std::initializer_list<const QListView *> views)
{
    m_spaceJobs.removeIf([this](const SpaceRequest &request) {
        if (spaceRequestIsCurrent(request)) {
            return false;
        }
        request.job->kill();
        return true;
    });
    for (const auto *view : views) {
        const bool network = view == m_networkLocations;
        const QModelIndex root = view->rootIndex();
        for (int row = 0; row < m_model->rowCount(root); ++row) {
            const QPersistentModelIndex index(m_model->index(row, NameColumn, root));
            const QUrl url = index.data(UrlRole).toUrl();
            if (entryKind(index) == EntryKind::NetworkDrive) {
                auto &locations = NetworkLocations::instance();
                const auto drive = locations.drive(index.data(DriveLetterIdRole).toString());
                const auto space = locations.space(drive);
                m_model->setSpace(index, space.total, space.available);
                locations.probe(drive);
                continue;
            }
            if (network) {
                const auto id = index.data(DriveLetterIdRole).toString();
                auto &locations = NetworkLocations::instance();
                locations.probeShortcut(id);
                if (locations.shortcutUnavailable(id)) {
                    continue;
                }
            }
            // A server URL without a share only lists shares and has no single capacity.
            const bool smbShare = network && url.scheme() == QLatin1String("smb") && !url.path().remove(QLatin1Char('/')).isEmpty();
            if ((!url.isLocalFile() && !smbShare) || std::any_of(m_spaceJobs.cbegin(), m_spaceJobs.cend(), [&index](const SpaceRequest &request) {
                return request.index == index;
            })) {
                continue;
            }
            if (!canReadSpace(index)) {
                m_model->setSpace(index, 0, 0);
                continue;
            }
            auto *job = KIO::fileSystemFreeSpace(url);
            if (network) {
                job->setUiDelegate(nullptr);
            }
            job->setParent(this);
            const SpaceRequest request{index, url, index.data(BaseStatusRole).toString(), job};
            m_spaceJobs.append(request);
            connect(job, &KJob::result, this, [this, request] {
                m_spaceJobs.removeIf([job = request.job](const SpaceRequest &pending) { return pending.job == job; });
                if (spaceRequestIsCurrent(request)) {
                    m_model->setSpace(request.index, request.job->error() ? 0 : request.job->size(), request.job->availableSize());
                }
            });
        }
    }
}

bool ThisPcView::canReadSpace(const QModelIndex &index) const
{
    if (entryKind(index) == EntryKind::NetworkShortcut) {
        return !NetworkLocations::instance().shortcutUnavailable(index.data(IdRole).toString());
    }
    const auto device = index.data(DeviceRole).value<QPersistentModelIndex>();
    if (!device.isValid()) {
        return true;
    }
    const auto *places = m_storageActions->places();
    if (device.model() != places) {
        return false;
    }
    const auto *access = places->deviceForIndex(device).as<Solid::StorageAccess>();
    return access && access->isAccessible();
}

bool ThisPcView::spaceRequestIsCurrent(const SpaceRequest &request) const
{
    return request.index.isValid() && request.index.data(UrlRole).toUrl() == request.url
        && request.index.data(BaseStatusRole).toString() == request.status && canReadSpace(request.index);
}

void ThisPcView::activate(const QModelIndex &index, OpenTarget target)
{
    if (!index.parent().isValid()) {
        return;
    }

    const QModelIndex name = index.siblingAtColumn(NameColumn);
    const auto kind = entryKind(name);
    const auto id = name.data(IdRole).toString();
    if (kind == EntryKind::NetworkDrive) {
        m_storageActions->openNetworkDrive(id, target);
        return;
    }
    if (kind == EntryKind::RegisteredVolume || kind == EntryKind::UnknownPartition) {
        openEncrypted(id, kind == EntryKind::UnknownPartition, name.data(Qt::DisplayRole).toString(), target);
        return;
    }
    if (const auto device = name.data(DeviceRole).value<QPersistentModelIndex>(); device.isValid()) {
        m_storageActions->openDevice(device, target);
    } else if (const auto url = name.data(UrlRole).toUrl(); url.isValid()) {
        Q_EMIT openRequested(url, target);
    }
}

bool ThisPcView::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_scroll->viewport() && event->type() == QEvent::Resize) {
        updateLayout();
    }
    if (event->type() == QEvent::FocusIn || event->type() == QEvent::MouseButtonPress) {
        const QPointer<ThisPcView> page(this);
        Q_EMIT activated();
        if (!page) {
            return true;
        }
    }
    const std::array<QAbstractItemView *, 5> views{m_folders, m_drives, m_removableDevices, m_networkLocations, m_details};
    if (event->type() == QEvent::MouseButtonPress) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->button() == Qt::LeftButton) {
            const auto hitsItem = [watched, position = mouse->position().toPoint()](const QAbstractItemView *view) {
                return watched == view->viewport() && view->indexAt(position).isValid();
            };
            if (std::none_of(views.begin(), views.end(), hitsItem)) {
                // Clear the current index as well to remove its focus indicator.
                for (auto *view : views) {
                    view->selectionModel()->clear();
                }
            }
        }
    }
    if (event->type() == QEvent::KeyPress) {
        const auto *key = static_cast<QKeyEvent *>(event);
        // Qt's item views can copy their display text even when WinixExplorer's Copy action is disabled.
        if (key->matches(QKeySequence::Copy)) {
            return true;
        }
    }
    if (event->type() == QEvent::MouseButtonRelease) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->button() == Qt::MiddleButton) {
            for (auto *view : views) {
                if (watched == view->viewport()) {
                    activate(view->indexAt(mouse->position().toPoint()).siblingAtColumn(NameColumn), OpenTarget::NewTab);
                    return true;
                }
            }
        }
    }
    if (event->type() == QEvent::Wheel) {
        auto *wheel = static_cast<QWheelEvent *>(event);
        if (wheel->modifiers().testFlag(Qt::ControlModifier)) {
            const qint64 delta = qint64(m_wheelDelta) + wheel->angleDelta().y();
            const int steps = delta / QWheelEvent::DefaultDeltasPerStep;
            m_wheelDelta = delta % QWheelEvent::DefaultDeltasPerStep;
            if (steps != 0) {
                Q_EMIT zoomRequested(steps);
            }
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void ThisPcView::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    const QPointer<ThisPcView> page(this);
    refresh();
    if (page && isVisible()) {
        m_storageActions->requestRescan();
        m_spaceTimer.start();
    }
}

void ThisPcView::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    m_storageActions->abandonNavigation();
    m_refreshTimer.stop();
    m_networkTimer.stop();
    m_spaceTimer.stop();
}

#include "moc_thispcview.cpp"
