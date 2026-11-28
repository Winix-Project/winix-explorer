// SPDX-License-Identifier: GPL-2.0-or-later

#include "winixexplorermainwindow.h"
#include "winixexplorerviewcontainer.h"
#include "winixexplorer_generalsettings.h"
#include "panels/places/placespanel.h"
#include "views/thispclocation.h"
#include "storage/placesgrouping.h"
#include "views/zoomlevelinfo.h"

#include <KActionCollection>
#include <KConfigGroup>
#include <KDirNotify>
#include <KFilePlacesModel>
#include <KMessageWidget>
#include <KPasswordDialog>
#include <KSharedConfig>
#include <KUrlNavigator>

#include <QAbstractProxyModel>
#include <QApplication>
#include <QContextMenuEvent>
#include <QDir>
#include <QLayout>
#include <QLineEdit>
#include <QListView>
#include <QTreeView>
#include <QHeaderView>
#include <QMenu>
#include <QPushButton>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

#include <algorithm>
#include <utility>

class ThisPcNavigationTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void unavailableLocationFallsBackToHome();
    void breadcrumbShortcut();
    void opensWithSystemKio();
    void removedFolderDoesNotAffectThisPc();
    void backgroundSubmenusUseNaturalWidth();
    void startsInSavedDetailsMode();
    void modernLayouts_data();
    void modernLayouts();
    void retriesCanceledRegisteredVolumeShortcut();
    void allHiddenPlacesCanBeShown();
};

void ThisPcNavigationTest::allHiddenPlacesCanBeShown()
{
    WinixExplorerMainWindow window;
    window.resize(900, 650);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *panel = window.findChild<PlacesPanel *>();
    QVERIFY(panel);
    auto *source = panel->model();
    while (auto *proxy = qobject_cast<QAbstractProxyModel *>(source)) source = proxy->sourceModel();
    auto *model = qobject_cast<KFilePlacesModel *>(source);
    QVERIFY(model);
    QTRY_VERIFY(model->rowCount() > 0);
    QList<QPair<QPersistentModelIndex, bool>> previous;
    for (int row = 0; row < model->rowCount(); ++row) {
        const auto index = model->index(row, 0);
        previous.append({index, WinixExplorer::PlacesGrouping::hidden(*model, index)});
    }
    const auto restore = qScopeGuard([&] {
        for (const auto &[index, hidden] : previous) {
            if (index.isValid()) WinixExplorer::PlacesGrouping::setHidden(*model, index, hidden);
        }
    });
    for (const auto &[index, hidden] : previous) {
        Q_UNUSED(hidden);
        WinixExplorer::PlacesGrouping::setHidden(*model, index, true);
    }
    panel->setAutoResizeItemsEnabled(true);
    panel->setShowAll(true);
    window.resize(900, 650);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::qWait(150); // Exercise the deferred icon-size calculation.
    QVERIFY(panel->iconSize().width() > 0);
}

void ThisPcNavigationTest::retriesCanceledRegisteredVolumeShortcut()
{
    if (!ThisPc::plugin()) {
        QSKIP("This case exercises registered shortcuts with the This PC plugin.");
    }
    QTemporaryDir source;
    QFile container(source.filePath(QStringLiteral("encrypted-test.hc")));
    QVERIFY(container.open(QIODevice::WriteOnly));
    container.write("password cancellation must not invoke the encryption helper");
    container.close();
    const QString id = QStringLiteral("592733a8-e0a2-4d33-86dd-d49f89d375c5");
    auto config = KSharedConfig::openConfig();
    auto volume = config->group(QStringLiteral("This PC Encrypted Volumes")).group(id);
    volume.writeEntry("Name", QStringLiteral("Cancellation test"));
    volume.writeEntry("Source", container.fileName());
    volume.writeEntry("Format", QStringLiteral("veracrypt"));
    config->sync();
    const auto cleanup = qScopeGuard([&] { volume.deleteGroup(); config->sync(); });
    const auto location = WinixExplorer::RegisteredVolumeUrl::url(id);
    int prompts = 0;
    QTimer rejectPassword;
    connect(&rejectPassword, &QTimer::timeout, this, [&] {
        for (auto *widget : QApplication::topLevelWidgets()) {
            if (auto *dialog = qobject_cast<KPasswordDialog *>(widget); dialog && dialog->isVisible()) {
                ++prompts;
                dialog->reject();
            }
        }
    });
    rejectPassword.start(20);
    WinixExplorerMainWindow window;
    window.openDirectories({location}, false);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_COMPARE(prompts, 1);
    QTRY_COMPARE(window.activeViewContainer()->url(), ThisPc::url());
    window.activeViewContainer()->setUrl(location);
    QTRY_COMPARE(prompts, 2);
    QTRY_COMPARE(window.activeViewContainer()->url(), ThisPc::url());
    rejectPassword.stop();
    // The shortcut must also unwind safely if its window is destroyed in the prompt.
    QPointer<WinixExplorerMainWindow> closing(new WinixExplorerMainWindow);
    QTimer closeWindow;
    connect(&closeWindow, &QTimer::timeout, this, [&] {
        for (auto *widget : QApplication::topLevelWidgets()) {
            if (auto *dialog = qobject_cast<KPasswordDialog *>(widget); dialog && dialog->isVisible()) {
                delete closing.data();
                closeWindow.stop();
                return;
            }
        }
    });
    closeWindow.start(20);
    closing->openDirectories({location}, false);
    closing->show();
    QTRY_VERIFY(closing.isNull());
}

void ThisPcNavigationTest::unavailableLocationFallsBackToHome()
{
    if (ThisPc::plugin()) {
        QSKIP("This case exercises the host without the plugin.");
    }
    QStandardPaths::setTestModeEnabled(true);
    GeneralSettings::self()->setEditableUrl(false);
    const auto home = QUrl::fromLocalFile(QDir::homePath());
    WinixExplorerMainWindow window;
    window.openDirectories({ThisPc::url()}, false);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *container = window.activeViewContainer();
    auto *navigator = container->urlNavigator();
    QCOMPARE(container->url(), home);
    QCOMPARE(navigator->locationUrl(), home);
    QVERIFY(!navigator->fileNavigator()->isHidden());
    const auto *places = window.findChild<PlacesPanel *>();
    QVERIFY(places);
    auto *model = places->model();
    for (int row = 0; row < model->rowCount(); ++row) {
        QVERIFY(model->index(row, 0).data(KFilePlacesModel::UrlRole).toUrl() != ThisPc::url());
    }

    auto *replaceLocation = window.actionCollection()->action(QStringLiteral("replace_location"));
    QVERIFY(replaceLocation);
    replaceLocation->trigger();
    navigator->lineEdit()->setText(ThisPc::url().toString());
    QTest::keyClick(navigator->lineEdit(), Qt::Key_Return);
    QCOMPARE(container->url(), home);
    QCOMPARE(navigator->locationUrl(), home);
    QVERIFY(!navigator->fileNavigator()->isHidden());
}

void ThisPcNavigationTest::breadcrumbShortcut()
{
    QStandardPaths::setTestModeEnabled(true);
    GeneralSettings::self()->setEditableUrl(false);
    const bool available = ThisPc::plugin() != nullptr;
    QTest::failOnWarning(QRegularExpression(QStringLiteral("\\bthispc\\b")));

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QUrl folder = QUrl::fromLocalFile(directory.path());
    WinixExplorerMainWindow window;
    window.openDirectories({folder}, false);
    window.resize(1200, 750);
    window.show();
    QVERIFY(QTest::qWaitForWindowActive(&window));

    auto *container = window.activeViewContainer();
    auto *navigator = container->urlNavigator();
    const QString buttonName = QStringLiteral("thisPcLocationButton");
    navigator->setLayoutDirection(Qt::LeftToRight);
    auto *fileNavigator = navigator->fileNavigator();
    const auto buttons = navigator->findChildren<QPushButton *>(buttonName);
    QCOMPARE(buttons.size(), 1);
    auto *button = buttons.constFirst();
    QCOMPARE(button->isVisible(), available);

    auto *replaceLocation = window.actionCollection()->action(QStringLiteral("replace_location"));
    QVERIFY(replaceLocation);
    replaceLocation->trigger();
    QTRY_VERIFY(navigator->isUrlEditable() && navigator->lineEdit()->hasFocus());
    QVERIFY(button->isHidden());
    QCOMPARE(navigator->layout()->contentsMargins(), QMargins());
    const QMargins nativeMargins = fileNavigator->contentsMargins();
    replaceLocation->trigger();
    QTRY_VERIFY(!navigator->isUrlEditable());
    QCOMPARE(button->isVisible(), available);
    const QMargins nativeVertical(0, nativeMargins.top(), 0, nativeMargins.bottom());
    const QMargins frameInsets = available && !window.hasRibbon() ? nativeVertical : QMargins{};
    const QMargins fileInsets = available || window.hasRibbon() ? nativeMargins - nativeVertical : nativeMargins;
    const QMargins leftInset(available ? nativeMargins.left() : 0, 0, 0, 0);
    QCOMPARE(navigator->layout()->contentsMargins(), frameInsets + leftInset);
    QCOMPARE(fileNavigator->contentsMargins(), fileInsets - leftInset);
    if (!available) {
        QCOMPARE(container->url(), folder);
        return;
    }

    QVERIFY(fileNavigator->isVisible());
    QTRY_COMPARE(button->geometry().right() + 1, fileNavigator->geometry().left());
    QTRY_COMPARE(button->height(), fileNavigator->contentsRect().height());

    navigator->setLayoutDirection(Qt::RightToLeft);
    const QMargins rightInset(0, 0, nativeMargins.right(), 0);
    QCOMPARE(navigator->layout()->contentsMargins(), frameInsets + rightInset);
    QCOMPARE(fileNavigator->contentsMargins(), fileInsets - rightInset);
    QTRY_COMPARE(button->geometry().left(), fileNavigator->geometry().right() + 1);
    navigator->setLayoutDirection(Qt::LeftToRight);
    QCOMPARE(navigator->layout()->contentsMargins(), frameInsets + leftInset);

    QTest::mouseClick(button, Qt::LeftButton);
    QTRY_COMPARE(container->url(), ThisPc::url());
    QVERIFY(navigator->fileNavigator()->isHidden());
    QCOMPARE(navigator->findChildren<QPushButton *>(buttonName), buttons);
    QVERIFY(button->isVisible());

    button->setFocus();
    QTest::keyClick(button, Qt::Key_Return);
    QTRY_VERIFY(navigator->isUrlEditable() && navigator->lineEdit()->hasFocus());
    QVERIFY(button->isHidden());
    QTest::keyClick(navigator->lineEdit(), Qt::Key_Escape);
    QTRY_VERIFY(button->isVisible());

    QVERIFY(QMetaObject::invokeMethod(&window, "goBack"));
    QTRY_COMPARE(container->url(), folder);
    QVERIFY(button->isVisible());

    auto *splitView = window.actionCollection()->action(QStringLiteral("split_view_menu"));
    QVERIFY(splitView);
    splitView->trigger();
    auto *other = window.activeViewContainer();
    QVERIFY(other != container);
    QTRY_VERIFY(button->isVisible());

    QTest::mouseClick(button, Qt::LeftButton);
    QTRY_COMPARE(window.activeViewContainer(), container);
    QTRY_COMPARE(container->url(), ThisPc::url());
    QCOMPARE(other->url(), folder);
}

void ThisPcNavigationTest::opensWithSystemKio()
{
    if (!ThisPc::plugin()) {
        QSKIP("Install the This PC plugin and its KIO metadata to exercise the dashboard.");
    }
    QStandardPaths::setTestModeEnabled(true);
    GeneralSettings::self()->setEditableUrl(false);
    QTest::failOnWarning(QRegularExpression(QStringLiteral("\\bthispc\\b")));

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QUrl folder = QUrl::fromLocalFile(directory.path());

    WinixExplorerMainWindow window;
    window.openDirectories(QList<QUrl>{ThisPc::url()}, false);
    window.resize(1100, 750);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *container = window.activeViewContainer();
    auto *navigator = container->urlNavigator();
    navigator->setUrlEditable(false);
    QCOMPARE(container->url(), ThisPc::url());
    QCOMPARE(navigator->locationUrl(), ThisPc::url());
    QVERIFY(navigator->fileNavigator()->isHidden());
    auto *button = navigator->findChild<QPushButton *>(QStringLiteral("thisPcLocationButton"));
    QVERIFY(button);
    QTRY_VERIFY(button->isVisible());
    QCOMPARE(button->text(), ThisPc::name());
    auto *dashboard = container->findChild<QWidget *>(QStringLiteral("thisPcView"));
    QVERIFY(dashboard);
    QVERIFY(dashboard->isVisible());

    auto *replaceLocation = window.actionCollection()->action(QStringLiteral("replace_location"));
    QVERIFY(replaceLocation);
    replaceLocation->trigger();
    QVERIFY(navigator->lineEdit()->hasFocus());
    navigator->lineEdit()->setText(directory.path());
    QTest::keyClick(navigator->lineEdit(), Qt::Key_Return);
    QTRY_COMPARE(container->url(), folder);
    QVERIFY(navigator->fileNavigator()->isVisible());

    // The standard widget can receive this URL directly from its embedded Places selector.
    navigator->fileNavigator()->setLocationUrl(ThisPc::url());
    QTRY_COMPARE(container->url(), ThisPc::url());
    QCOMPARE(navigator->fileNavigator()->locationUrl(), folder);
    QVERIFY(button->isVisible());

    QVERIFY(QMetaObject::invokeMethod(&window, "goBack"));
    QTRY_COMPARE(container->url(), folder);
    QVERIFY(QMetaObject::invokeMethod(&window, "goForward"));
    QTRY_COMPARE(container->url(), ThisPc::url());
    QVERIFY(QMetaObject::invokeMethod(&window, "goBack"));
    QTRY_COMPARE(container->url(), folder);

    auto *places = window.findChild<PlacesPanel *>();
    QVERIFY(places);
    auto *model = qobject_cast<QAbstractProxyModel *>(places->model());
    QVERIFY(model);
    const auto *source = qobject_cast<KFilePlacesModel *>(model->sourceModel());
    QVERIFY(source);
    const auto thisPcPlace = model->mapFromSource(source->closestItem(ThisPc::url()));
    QCOMPARE(thisPcPlace.data(KFilePlacesModel::UrlRole).toUrl(), ThisPc::url());
    places->setCurrentIndex(thisPcPlace);
    QTest::keyClick(places, Qt::Key_Return);
    QTRY_COMPARE(container->url(), ThisPc::url());
    QVERIFY(QMetaObject::invokeMethod(&window, "goBack"));
    QTRY_COMPARE(container->url(), folder);

    replaceLocation->trigger();
    QTest::keyClicks(navigator->lineEdit(), ThisPc::url().toString());
    QTest::keyClick(navigator->lineEdit(), Qt::Key_Return);
    QTRY_COMPARE(container->url(), ThisPc::url());
    QVERIFY(button->isVisible());
    // The KIO scheduler starts jobs on a later event-loop iteration.
    QTest::qWait(100);
}

void ThisPcNavigationTest::removedFolderDoesNotAffectThisPc()
{
    if (!ThisPc::plugin()) {
        QSKIP("Install the This PC plugin and its KIO metadata to exercise the dashboard.");
    }
    QStandardPaths::setTestModeEnabled(true);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QDir parent(directory.path());
    const QString folderName = QStringLiteral("removable");
    QVERIFY(parent.mkdir(folderName));
    const QUrl folder = QUrl::fromLocalFile(parent.filePath(folderName));

    WinixExplorerMainWindow dashboardWindow;
    dashboardWindow.openDirectories({folder}, false);
    dashboardWindow.show();
    auto *dashboard = dashboardWindow.activeViewContainer();
    QTRY_COMPARE(dashboard->rootItem().url(), folder);

    WinixExplorerMainWindow folderWindow;
    folderWindow.openDirectories({folder}, false);
    folderWindow.show();
    auto *folderView = folderWindow.activeViewContainer();
    QTRY_COMPARE(folderView->rootItem().url(), folder);

    QSignalSpy dashboardRemoved(dashboard->view(), &WinixExplorerView::currentDirectoryRemoved);
    QSignalSpy folderRemoved(folderView->view(), &WinixExplorerView::currentDirectoryRemoved);
    dashboard->setUrl(ThisPc::url());
    QCOMPARE(dashboard->url(), ThisPc::url());
    QVERIFY(parent.rmdir(folderName));
    org::kde::KDirNotify::emitFilesRemoved({folder});

    QTRY_VERIFY(!folderRemoved.isEmpty());
    QTRY_COMPARE(folderView->url(), QUrl::fromLocalFile(parent.absolutePath()));
    QCOMPARE(dashboardRemoved.size(), 0);
    QCOMPARE(dashboard->url(), ThisPc::url());
    const auto *warning = dashboard->findChild<KMessageWidget *>();
    QVERIFY(warning);
    QVERIFY(warning->isHidden());
}

void ThisPcNavigationTest::backgroundSubmenusUseNaturalWidth()
{
    if (!ThisPc::plugin()) {
        QSKIP("Install the This PC plugin and its KIO metadata to exercise the dashboard.");
    }
    QStandardPaths::setTestModeEnabled(true);
    WinixExplorerMainWindow window;
    window.openDirectories({ThisPc::url()}, false);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *dashboard = window.activeViewContainer()->findChild<QWidget *>(QStringLiteral("thisPcView"));
    QVERIFY(dashboard);

    QList<int> minimumWidths;
    QObject context;
    QTimer::singleShot(0, &context, [&minimumWidths] {
        if (auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget())) {
            const auto submenus = menu->findChildren<QMenu *>();
            for (const auto *submenu : submenus) {
                minimumWidths.append(submenu->minimumWidth());
            }
            menu->close();
        }
    });
    const QPoint position = dashboard->rect().center();
    QContextMenuEvent event(QContextMenuEvent::Mouse, position, dashboard->mapToGlobal(position));
    QApplication::sendEvent(dashboard, &event);

    QVERIFY(!minimumWidths.isEmpty());
    for (const int minimumWidth : std::as_const(minimumWidths)) {
        QCOMPARE(minimumWidth, 0);
    }
}

void ThisPcNavigationTest::startsInSavedDetailsMode()
{
    if (!ThisPc::plugin()) {
        QSKIP("Install the This PC plugin and its KIO metadata to exercise the dashboard.");
    }
    QStandardPaths::setTestModeEnabled(true);
    auto settings = KSharedConfig::openConfig()->group(QStringLiteral("This PC"));
    const auto key = QStringLiteral("ViewMode");
    const auto savedMode = settings.readEntry(key, QVariant());
    const auto restoreMode = qScopeGuard([&] {
        if (savedMode.isValid()) {
            settings.writeEntry(key, savedMode);
        } else {
            settings.deleteEntry(key);
        }
        settings.sync();
    });
    settings.writeEntry(key, int(WinixExplorerView::DetailsView));
    QVERIFY(settings.sync());

    WinixExplorerMainWindow window;
    window.openDirectories({ThisPc::url()}, false);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    const auto *dashboard = window.activeViewContainer()->findChild<QWidget *>(QStringLiteral("thisPcView"));
    QVERIFY(dashboard);
    const auto *details = dashboard->findChild<QWidget *>(QStringLiteral("thisPcDetails"));
    const auto *drives = dashboard->findChild<QWidget *>(QStringLiteral("thisPcDrives"));
    QVERIFY(details && drives);
    QVERIFY(details->isVisible());
    QVERIFY(!drives->isVisible());

    auto *iconsAction = window.actionCollection()->action(QStringLiteral("icons"));
    QVERIFY(iconsAction);
    iconsAction->trigger();
    QVERIFY(drives->isVisible());
    QVERIFY(!details->isVisible());
}

void ThisPcNavigationTest::modernLayouts_data()
{
    QTest::addColumn<int>("mode");
    QTest::addColumn<QString>("actionName");
    QTest::newRow("details") << int(WinixExplorerView::ExplorerDetailsView) << QStringLiteral("explorer_details");
    QTest::newRow("tiles") << int(WinixExplorerView::TilesView) << QStringLiteral("ribbon_tiles");
    QTest::newRow("content") << int(WinixExplorerView::ContentView) << QStringLiteral("ribbon_content");
}

void ThisPcNavigationTest::modernLayouts()
{
    if (!ThisPc::plugin()) {
        QSKIP("Install the This PC plugin and its KIO metadata to exercise its layouts.");
    }
    QFETCH(int, mode);
    QFETCH(QString, actionName);
    QStandardPaths::setTestModeEnabled(true);
    auto settings = KSharedConfig::openConfig()->group(QStringLiteral("This PC"));
    const auto original = settings.entryMap();
    const auto restore = qScopeGuard([&] {
        settings.deleteGroup();
        for (auto it = original.cbegin(); it != original.cend(); ++it) {
            settings.writeEntry(it.key(), it.value());
        }
        settings.sync();
    });
    settings.deleteGroup();
    QVERIFY(settings.sync());
    const auto layoutMode = WinixExplorerView::Mode(mode);
    const int mediumZoom = ZoomLevelInfo::zoomLevelForIconSize(QSize(48, 48));
    int savedZoom = -1;
    {
        WinixExplorerMainWindow window;
        window.openDirectories({ThisPc::url()}, false);
        window.resize(1200, 800);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *view = window.activeViewContainer()->view();
        QCOMPARE(view->viewMode(), WinixExplorerView::IconsView);
        QCOMPARE(view->zoomLevel(), mediumZoom);
        const auto *dashboard = view->findChild<QWidget *>(QStringLiteral("thisPcView"));
        QVERIFY(dashboard);
        auto *drives = dashboard->findChild<QListView *>(QStringLiteral("thisPcDrives"));
        auto *table = dashboard->findChild<QTreeView *>(QStringLiteral("thisPcDetails"));
        QVERIFY(drives && table);
        for (const auto &name : {QStringLiteral("explorer_details"), QStringLiteral("ribbon_tiles"), QStringLiteral("ribbon_content")}) {
            const auto *action = window.actionCollection()->action(name);
            QVERIFY(action && action->isEnabled());
        }
        auto *action = window.actionCollection()->action(actionName);
        action->trigger();
        QCOMPARE(view->viewMode(), layoutMode);
        QVERIFY(action->isChecked());
        QCOMPARE(table->isVisible(), layoutMode == WinixExplorerView::ExplorerDetailsView);
        QCOMPARE(drives->isVisible(), layoutMode != WinixExplorerView::ExplorerDetailsView);
        QCOMPARE(drives->model()->columnCount(), 5);
        const auto drive = drives->model()->index(0, 0, drives->rootIndex());
        QVERIFY(drive.isValid());
        // Capacity updates must reach the shared table/card model in every layout.
        QTRY_VERIFY(!drive.siblingAtColumn(1).data().toString().isEmpty());
        QTRY_VERIFY(!drive.siblingAtColumn(2).data().toString().isEmpty());
        if (layoutMode == WinixExplorerView::ExplorerDetailsView) {
            QVERIFY(!table->header()->styleSheet().isEmpty());
            QCOMPARE(table->indentation(), 0);
        } else if (layoutMode == WinixExplorerView::ContentView) {
            QCOMPARE(drives->gridSize().width(), drives->width());
            QVERIFY(drives->gridSize().height() >= 3 * drives->fontMetrics().height());
        } else {
            QVERIFY(drives->gridSize().width() * 2 <= drives->width());
        }
        // Each layout retains its own zoom while switching back to Medium.
        savedZoom = view->zoomLevel() + 1;
        view->setZoomLevel(savedZoom);
        view->setViewMode(WinixExplorerView::IconsView);
        QCOMPARE(view->zoomLevel(), mediumZoom);
        action->trigger();
        QCOMPARE(view->zoomLevel(), savedZoom);
        QCOMPARE(settings.readEntry("ViewMode", -1), mode);
        const auto captures = qEnvironmentVariable("WINIX_THISPC_LAYOUT_CAPTURE_DIR");
        if (!captures.isEmpty()) {
            QVERIFY(QDir().mkpath(captures));
            QTest::qWait(150);
            QVERIFY(window.grab().save(captures + QLatin1Char('/') + QString::fromLatin1(QTest::currentDataTag()) + QStringLiteral(".png")));
        }
        // The same real system drive opens through the active item view in every layout.
        QAbstractItemView *active = layoutMode == WinixExplorerView::ExplorerDetailsView ? static_cast<QAbstractItemView *>(table) : drives;
        active->setCurrentIndex(drive);
        active->setFocus();
        QTest::keyClick(active, Qt::Key_Return);
        QTRY_COMPARE(window.activeViewContainer()->url(), QUrl::fromLocalFile(QStringLiteral("/")));
        QVERIFY(QMetaObject::invokeMethod(&window, "goBack"));
        QTRY_COMPARE(window.activeViewContainer()->url(), ThisPc::url());
        QCOMPARE(view->viewMode(), layoutMode);
        QCOMPARE(view->zoomLevel(), savedZoom);
    }
    // A new dashboard must load the actual saved value, including the appended modes.
    WinixExplorerMainWindow reopened;
    reopened.openDirectories({ThisPc::url()}, false);
    reopened.show();
    QVERIFY(QTest::qWaitForWindowExposed(&reopened));
    auto *view = reopened.activeViewContainer()->view();
    QCOMPARE(view->viewMode(), layoutMode);
    QCOMPARE(view->zoomLevel(), savedZoom);
    auto *medium = reopened.actionCollection()->action(QStringLiteral("ribbon_icon_size_48"));
    if (medium) {
        medium->trigger();
    } else {
        reopened.actionCollection()->action(QStringLiteral("icons"))->trigger();
    }
    QCOMPARE(view->viewMode(), WinixExplorerView::IconsView);
    QCOMPARE(view->zoomLevel(), mediumZoom);
}

QTEST_MAIN(ThisPcNavigationTest)
#include "thispcnavigationtest.moc"
