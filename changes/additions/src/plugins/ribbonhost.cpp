// SPDX-License-Identifier: GPL-2.0-or-later

#include "ribbonhost.h"
#include "ribbonplugin.h"

#include "winixexplorer_generalsettings.h"
#include "winixexplorermainwindow.h"
#include "winixexplorerplacesmodelsingleton.h"
#include "winixexplorerviewcontainer.h"
#include "fileshortcut.h"
#include "views/winixexplorerviewactionhandler.h"
#include "views/thispclocation.h"
#include "views/zoomlevelinfo.h"

#include <KActionCollection>
#include <KActionMenu>
#include <KCoreUrlNavigator>
#include <KFileCopyToMenu>
#include <KFileItemActions>
#include <KFileItemListProperties>
#include <KIO/Paste>
#include <KLocalizedString>
#include <KPluginMetaData>
#include <KProtocolManager>
#include <KUrlMimeData>

#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QDockWidget>
#include <QFileInfo>
#include <QMenu>
#include <QMimeDatabase>
#include <QPluginLoader>
#include <QTimer>

namespace
{
using namespace Qt::StringLiterals;

QList<QUrl> copiedShortcutTargets()
{
    const auto *data = QApplication::clipboard()->mimeData();
    if (!data || KIO::isClipboardDataCut(data)) {
        return {};
    }

    auto urls = KUrlMimeData::urlsFromMimeData(data, KUrlMimeData::PreferLocalUrls);
    urls.removeIf([](const QUrl &url) {
        const QString name = url.adjusted(QUrl::StripTrailingSlash).fileName();
        if (name.isEmpty() || name.contains(u'/') || name.contains(QChar::Null)) {
            return true;
        }
        if (url.isLocalFile()) {
            const QFileInfo item(url.toLocalFile());
            return !item.isFile() && !item.isDir();
        }
        return !KProtocolManager::supportsReading(url);
    });
    return urls;
}

QString shortcutDestination(const WinixExplorerViewContainer *container)
{
    return container ? WinixExplorer::FileShortcut::writableLocalDirectory(container->url()) : QString();
}

void addPasteShortcut(WinixExplorerMainWindow &window)
{
    auto *action = window.actionCollection()->addAction(u"ribbon_paste_shortcut"_s);
    action->setText(i18nc("ribbon command", "Paste shortcut"));
    action->setIcon(QIcon::fromTheme(u"edit-link"_s));
    action->setToolTip(i18nc("@info:tooltip", "Create shortcuts to copied files and folders"));

    const auto update = [&window, action] {
        action->setEnabled(!shortcutDestination(window.activeViewContainer()).isEmpty() && !copiedShortcutTargets().isEmpty());
    };
    QObject::connect(QApplication::clipboard(), &QClipboard::dataChanged, action, update, Qt::QueuedConnection);
    QObject::connect(&window, &WinixExplorerMainWindow::urlChanged, action, update);
    QObject::connect(window.actionCollection()->action(u"edit_paste"_s), &QAction::enabledChanged, action, update);
    update();

    QObject::connect(action, &QAction::triggered, &window, [&window, update] {
        auto *container = window.activeViewContainer();
        const QString path = shortcutDestination(container);
        if (path.isEmpty()) {
            update();
            return;
        }
        const auto urls = copiedShortcutTargets();
        const QDir destination(path);
        int failures = 0;
        for (const auto &url : urls) {
            if (!WinixExplorer::FileShortcut::create(destination, url)) {
                ++failures;
            }
        }
        if (failures > 0) {
            container->showMessage(i18ncp("@info", "Could not create %1 shortcut.", "Could not create %1 shortcuts.", failures), KMessageWidget::Error);
        }
        update();
    });
}

void makePanesMutuallyExclusive(WinixExplorerMainWindow &window)
{
    auto *preview = window.findChild<QDockWidget *>(u"winixPreviewDock"_s);
    auto *details = window.findChild<QDockWidget *>(u"infoDock"_s);
    if (!preview || !details || !window.actionCollection()->action(u"show_information_panel"_s)) {
        return;
    }

    const auto activate = [&window](QDockWidget *active, QDockWidget *other) {
        const auto area = window.dockWidgetArea(active);
        other->hide();
        // A hidden dock can retain its old tab group while being omitted from
        // tabifiedDockWidgets(). Detach it explicitly to repair saved layouts.
        window.removeDockWidget(other);
        window.addDockWidget(area == Qt::NoDockWidgetArea ? Qt::RightDockWidgetArea : area, other);
        other->hide();
    };
    // A checked native action means "open", including an inactive dock tab.
    // visibilityChanged alone cannot enforce exclusivity for tabified panes.
    QObject::connect(preview->toggleViewAction(), &QAction::toggled, &window, [=](bool checked) {
        if (checked) {
            activate(preview, details);
        }
    });
    QObject::connect(details->toggleViewAction(), &QAction::toggled, &window, [=](bool checked) {
        if (checked) {
            activate(details, preview);
        }
    });
    QObject::connect(preview, &QDockWidget::visibilityChanged, &window, [=](bool visible) {
        if (visible) {
            activate(preview, details);
        }
    });
    QObject::connect(details, &QDockWidget::visibilityChanged, &window, [=](bool visible) {
        if (visible) {
            activate(details, preview);
        }
    });
    QTimer::singleShot(0, &window, [=, &window] {
        if (!preview->isHidden()) {
            activate(preview, details);
        } else {
            // Also detach the old group when both panes were saved closed.
            activate(details, preview);
        }
    });
}

void addHistory(WinixExplorerMainWindow &window)
{
    auto *historyAction = window.actionCollection()->add<KActionMenu>(QStringLiteral("ribbon_history"));
    historyAction->setText(i18nc("@action:intoolbar", "Navigation History"));
    historyAction->setIcon(QIcon::fromTheme(QStringLiteral("go-down")));
    historyAction->setPopupMode(QToolButton::InstantPopup);
    historyAction->setEnabled(false);
    auto *menu = historyAction->menu();
    QObject::connect(menu, &QMenu::aboutToShow, &window, [&window, menu] {
        menu->clear();
        constexpr int maximumEntries = 12;
        const auto *history = window.activeViewContainer()->urlNavigatorInternalWithHistory();
        const int current = history->historyIndex();
        const int first = qMax(0, current - maximumEntries / 2);
        const int last = qMin(history->historySize(), first + maximumEntries);
        for (int index = first; index < last; ++index) {
            auto *entry = WinixExplorerMainWindow::urlNavigatorHistoryAction(history->locationUrl(index), index, menu);
            entry->setCheckable(true);
            entry->setChecked(index == current);
            menu->addAction(entry);
        }
    });
    QObject::connect(menu, &QMenu::triggered, &window, [&window](QAction *entry) {
        auto *history = window.activeViewContainer()->urlNavigatorInternalWithHistory();
        const int offset = entry->data().toInt() - history->historyIndex();
        for (int step = 0; step < qAbs(offset); ++step) {
            if (!(offset > 0 ? history->goBack() : history->goForward())) {
                break;
            }
        }
    });
    QObject::connect(&window, &WinixExplorerMainWindow::ribbonContextChanged, historyAction, [&window, historyAction] {
        historyAction->setEnabled(window.activeViewContainer() && window.activeViewContainer()->urlNavigatorInternalWithHistory()->historySize() > 1);
    });
}

void addPlacesGroupActions(WinixExplorerMainWindow &window)
{
    using enum KFilePlacesModel::GroupType;
    const struct {
        const char *id;
        KFilePlacesModel::GroupType group;
        QString label;
    } groups[] = {
        {"ribbon_show_places", PlacesType, i18nc("@action:inmenu", "Show Places")},
        {"ribbon_show_remote", RemoteType, i18nc("@action:inmenu", "Show Remote")},
        {"ribbon_show_recent", RecentlySavedType, i18nc("@action:inmenu", "Show Recent")},
        {"ribbon_show_search_for", SearchForType, i18nc("@action:inmenu", "Show Search For")},
        {"ribbon_show_devices", DevicesType, i18nc("@action:inmenu", "Show Devices")},
        {"ribbon_show_removable_devices", RemovableDevicesType, i18nc("@action:inmenu", "Show Removable Devices")},
        {"ribbon_show_tags", TagsType, i18nc("@action:inmenu", "Show Tags")},
    };
    auto *model = WinixExplorerPlacesModelSingleton::instance().placesModel();
    for (const auto &[id, group, label] : groups) {
        auto *action = window.actionCollection()->addAction(QString::fromLatin1(id));
        action->setText(label);
        action->setCheckable(true);
        const auto sync = [model, action, group = group] {
            action->setChecked(!model->isGroupHidden(group));
        };
        QObject::connect(model, &KFilePlacesModel::reloaded, action, sync);
        QObject::connect(action, &QAction::triggered, model, [model, group = group](bool show) {
            model->setGroupHidden(group, !show);
        });
        sync();
    }
}

void addViewActions(WinixExplorerMainWindow &window)
{
    WinixExplorer::ensureIconSizeActions(window);
    addPlacesGroupActions(window);
    auto *actions = window.actionCollection();

    auto *selectionMarkers = actions->addAction(u"ribbon_selection_markers"_s);
    selectionMarkers->setText(i18nc("@action:intoolbar", "Show Selection Markers"));
    selectionMarkers->setCheckable(true);
    QObject::connect(selectionMarkers, &QAction::triggered, &window, [](bool checked) {
        GeneralSettings::setShowSelectionToggle(checked);
        GeneralSettings::self()->save();
    });
    const auto syncMarkers = [&window, selectionMarkers] {
        const auto *container = window.activeViewContainer();
        selectionMarkers->setEnabled(container && container->url() != ThisPc::url());
        selectionMarkers->setChecked(GeneralSettings::showSelectionToggle());
    };
    QObject::connect(&window, &WinixExplorerMainWindow::ribbonContextChanged, selectionMarkers, syncMarkers);
    QObject::connect(GeneralSettings::self(), &KCoreConfigSkeleton::configChanged, selectionMarkers, [&window, syncMarkers] {
        syncMarkers();
        for (auto *container : window.viewContainers()) {
            container->view()->updateSelectionMarkers();
        }
    });
    syncMarkers();

    auto *extensions = WinixExplorerViewActionHandler::createFileNameExtensionsAction(actions);
    const auto syncExtensions = [&window, extensions] {
        const auto *container = window.activeViewContainer();
        extensions->setEnabled(container && container->url() != ThisPc::url());
    };
    QObject::connect(&window, &WinixExplorerMainWindow::ribbonContextChanged, extensions, syncExtensions);
    syncExtensions();

    auto *compact = WinixExplorerViewActionHandler::createCompactViewAction(actions);
    const auto syncCompact = [&window, compact] {
        const auto *container = window.activeViewContainer();
        compact->setEnabled(container && container->url() != ThisPc::url() && container->view()->viewMode() == WinixExplorerView::ExplorerDetailsView);
    };
    QObject::connect(&window, &WinixExplorerMainWindow::ribbonContextChanged, compact, syncCompact);
    syncCompact();

    auto *fit = actions->addAction(u"ribbon_fit_columns"_s);
    fit->setText(i18nc("@action:intoolbar", "Size All Columns to Fit"));
    QObject::connect(fit, &QAction::triggered, &window, [&window] {
        window.activeViewContainer()->view()->fitColumnsToContents();
    });
    const auto syncFit = [&window, fit] {
        const auto *container = window.activeViewContainer();
        fit->setEnabled(container && container->url() != ThisPc::url() && WinixExplorerView::isDetailsMode(container->view()->viewMode()));
    };
    QObject::connect(&window, &WinixExplorerMainWindow::ribbonContextChanged, fit, syncFit);
    syncFit();
}

void addSelectionActions(WinixExplorerMainWindow &window)
{
    auto *actions = window.actionCollection();
    auto *clear = actions->addAction(u"ribbon_select_none"_s);
    clear->setText(i18nc("@action:intoolbar", "Select None"));
    QObject::connect(clear, &QAction::triggered, &window, [&window] {
        window.activeViewContainer()->view()->clearSelection();
    });

    auto *open = actions->addAction(u"ribbon_open_selection"_s);
    open->setText(i18nc("@action:intoolbar", "Open"));
    QObject::connect(open, &QAction::triggered, &window, [&window] {
        window.activeViewContainer()->view()->activateSelection();
    });

    QObject::connect(&window, &WinixExplorerMainWindow::ribbonContextChanged, clear, [&window, clear, open] {
        const auto *container = window.activeViewContainer();
        const bool selected = container && container->url() != ThisPc::url() && container->view()->selectedItemsCount() > 0;
        clear->setEnabled(selected);
        open->setEnabled(selected);
    });
    clear->setEnabled(false);
    open->setEnabled(false);

    auto *openWith = new KFileItemActions(&window);
    openWith->setParentWidget(&window);

    for (const auto *name : {"copyTo_submenu", "moveTo_submenu"}) {
        const bool move = QByteArrayView(name) == "moveTo_submenu";
        auto *action = actions->add<KActionMenu>(move ? u"ribbon_move_to"_s : u"ribbon_copy_to"_s);
        action->setText(move ? i18nc("@action:intoolbar", "Move To") : i18nc("@action:intoolbar", "Copy To"));
        action->setPopupMode(QToolButton::InstantPopup);
        auto *destinations = new KFileCopyToMenu(&window);
        destinations->setAutoErrorHandlingEnabled(true);
        auto *menu = action->menu();
        auto *generated = new QMenu(menu);
        destinations->addActionsTo(generated);
        for (auto *entry : generated->actions()) {
            if (entry->objectName() == QString::fromLatin1(name) && entry->menu()) {
                auto *destinationsMenu = entry->menu();
                QObject::connect(menu, &QMenu::aboutToShow, action, [&window, menu, destinations, destinationsMenu] {
                    menu->clear();
                    destinations->setUrls(window.activeViewContainer()->view()->selectedItems().urlList());
                    QMetaObject::invokeMethod(destinationsMenu, "aboutToShow");
                    menu->addActions(destinationsMenu->actions());
                });
                break;
            }
        }
        QObject::connect(&window, &WinixExplorerMainWindow::ribbonContextChanged, action, [&window, action, move] {
            const auto *container = window.activeViewContainer();
            if (!container || container->url() == ThisPc::url() || !container->view()->selectedItemsCount()) {
                action->setEnabled(false);
                return;
            }
            const KFileItemListProperties properties(container->view()->selectedItems());
            action->setEnabled(move ? properties.supportsMoving() : properties.supportsReading());
        });
        action->setEnabled(false);
    }

    auto *chooseApplication = actions->add<KActionMenu>(u"ribbon_open_with"_s);
    chooseApplication->setText(i18nc("@action:intoolbar", "Open With"));
    chooseApplication->setPopupMode(QToolButton::InstantPopup);
    chooseApplication->setEnabled(false);
    QObject::connect(chooseApplication->menu(), &QMenu::aboutToShow, chooseApplication, [&window, chooseApplication, openWith] {
        auto *menu = chooseApplication->menu();
        menu->clear();
        openWith->setItemListProperties(KFileItemListProperties(window.activeViewContainer()->view()->selectedItems()));
        openWith->insertOpenWithActionsTo(nullptr, menu, {qApp->desktopFileName()});

        // Keep KIO's application order and move its alternatives into this menu.
        for (auto *entry : menu->actions()) {
            if (auto *alternatives = entry->menu(); alternatives && entry->objectName() == u"openWith_submenu") {
                for (auto *alternative : alternatives->actions()) {
                    alternatives->removeAction(alternative);
                    alternative->setParent(menu);
                    menu->insertAction(entry, alternative);
                }
                delete alternatives;
            } else if (!entry->menu()) {
                // Let clear() dispose of the generated actions on the next opening.
                entry->setParent(menu);
            }
        }
    });
    QObject::connect(open, &QAction::changed, chooseApplication, [open, chooseApplication] {
        chooseApplication->setEnabled(open->isEnabled());
    });
}

WinixExplorer::RibbonContext context(const WinixExplorerMainWindow &window)
{
    WinixExplorer::RibbonContext state;
    const auto *container = window.activeViewContainer();
    if (!container) {
        return state;
    }

    state.location = container->url();
    state.locationActions = container->view()->locationActions();
    if (state.location.isLocalFile()) {
        const auto *places = WinixExplorerPlacesModelSingleton::instance().placesModel();
        const auto closest = places->closestItem(state.location);
        state.drive = closest.isValid() && places->isDevice(closest)
            && places->url(closest).matches(state.location, QUrl::StripTrailingSlash);
    }
    state.locationName = state.location == ThisPc::url() ? ThisPc::name() : container->placesText();
    if (container->isSearchModeEnabled()) {
        state.searchText = container->searchText();
        state.searchTools = container->searchTools();
        state.locationName = container->searchPath().adjusted(QUrl::StripTrailingSlash).fileName();
    }
    state.selection = container->view()->selectedItems();
    const auto &selection = state.selection;
    const QMimeDatabase mimeTypes;
    for (const auto &item : selection) {
        if (item.isDir()) {
            continue;
        }
        // Extension matching avoids file reads while a directory is still being listed.
        const auto mime = item.isMimeTypeKnown() ? item.currentMimeType() : mimeTypes.mimeTypeForFile(item.name(), QMimeDatabase::MatchExtension);
        state.selectedMimeTypes.append(mime.name());
    }
    if (selection.size() == 1) {
        const auto &item = selection.first();
        state.shortcutSelected = item.isLink();
        state.applicationSelected = item.isLocalFile() && item.isFile() && item.isExecutable();
    }
    return state;
}
}

void WinixExplorer::ensureIconSizeActions(WinixExplorerMainWindow &window)
{
    const auto update = [&window](QAction *action, int level) {
        const auto *container = window.activeViewContainer();
        const auto *view = container ? container->view() : nullptr;
        action->setEnabled(view);
        action->setChecked(view && view->viewMode() == WinixExplorerView::IconsView && view->zoomLevel() == level);
    };
    auto *collection = window.actionCollection();
    for (const int size : {256, 96, 48, 16}) {
        const auto id = u"ribbon_icon_size_%1"_s.arg(size);
        const int level = ZoomLevelInfo::zoomLevelForIconSize(QSize(size, size));
        auto *action = collection->action(id);
        if (!action) {
            action = collection->addAction(id);
            action->setText(i18nc("@action:intoolbar", "%1 px Icons", size));
            action->setCheckable(true);
            const auto sync = [update, action, level] { update(action, level); };
            QObject::connect(action, &QAction::triggered, &window, [&window, level, sync] {
                auto *view = window.activeViewContainer()->view();
                view->setViewMode(WinixExplorerView::IconsView);
                view->setZoomLevel(level);
                sync();
            });
            QObject::connect(&window, &WinixExplorerMainWindow::ribbonContextChanged, action, sync);
        }
        update(action, level);
    }
}

bool WinixExplorer::installRibbon(WinixExplorerMainWindow &window)
{
    const auto metadata = KPluginMetaData::findPluginById(u"winixexplorer"_s, u"ribbon"_s);
    if (!metadata.isValid()) {
        return false;
    }
    QPluginLoader loader(metadata.fileName());
    auto *plugin = qobject_cast<RibbonPlugin *>(loader.instance());
    if (!plugin) {
        return false;
    }

    makePanesMutuallyExclusive(window);
    addHistory(window);
    addViewActions(window);
    addSelectionActions(window);
    addPasteShortcut(window);
    plugin->install(window, [&window] { return context(window); }, [&window](const QString &query) {
        if (auto *container = window.activeViewContainer()) {
            if (query.isEmpty()) {
                container->setSearchModeEnabled(false);
            } else {
                container->submitSearch(query);
            }
        }
    });
    return true;
}
