// SPDX-License-Identifier: GPL-2.0-or-later

#include "winixexplorermainwindow.h"
#include "winixexplorerviewcontainer.h"
#include "winixexplorer_generalsettings.h"
#include "panels/places/placespanel.h"
#include "storage/networklocations.h"
#include "storage/driveletters.h"
#include "views/thispclocation.h"

#include <KActionCollection>
#include <KDirNotify>
#include <KFilePlacesModel>
#include <KMessageWidget>
#include <KUrlNavigator>

#include <QAbstractProxyModel>
#include <QApplication>
#include <QContextMenuEvent>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QProcess>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QToolButton>

#include <algorithm>
#include <utility>

class ThisPcNavigationTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void opensWithSystemKio();
    void removedFolderDoesNotAffectThisPc();
    void backgroundSubmenusUseNaturalWidth();
    void networkDriveOperations();
    void networkDriveRemovedAfterRestart();
    void networkShortcutOperations();
};

void ThisPcNavigationTest::opensWithSystemKio()
{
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
    auto *button = navigator->findChild<QToolButton *>(QStringLiteral("thisPcLocationButton"));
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

namespace
{
QModelIndex networkRow(QListView *view, const QString &name)
{
    const auto root = view->rootIndex();
    for (int row = 0; row < view->model()->rowCount(root); ++row) {
        const auto index = view->model()->index(row, 0, root);
        const auto label = index.data().toString();
        if (label == name || label.startsWith(name + QStringLiteral(" ("))) {
            return index;
        }
    }
    return QModelIndex();
}

QStringList networkMenu(QListView *view, const QModelIndex &index, const QString &trigger = {})
{
    QStringList actions;
    if (!index.isValid()) {
        return actions;
    }
    view->scrollTo(index);
    auto *viewport = view->viewport();
    const auto position = view->visualRect(index).center();
    QObject context;
    QTimer::singleShot(0, &context, [&] {
        if (auto *popup = qobject_cast<QMenu *>(QApplication::activePopupWidget())) {
            const auto entries = popup->actions();
            for (auto *action : entries) {
                if (action->isEnabled() && !action->isSeparator()) {
                    actions.append(action->text());
                    if (action->text() == trigger) {
                        action->trigger();
                    }
                }
            }
            popup->close();
        }
    });
    QContextMenuEvent event(QContextMenuEvent::Mouse, position, viewport->mapToGlobal(position));
    QApplication::sendEvent(viewport, &event);
    return actions;
}
}

void ThisPcNavigationTest::networkDriveOperations()
{
    const auto mountPoint = qEnvironmentVariable("WINIXEXPLORER_TEST_NETWORK_MOUNT");
    const auto stopNetwork = qEnvironmentVariable("WINIXEXPLORER_TEST_NETWORK_DOWN");
    const auto restoreNetwork = qEnvironmentVariable("WINIXEXPLORER_TEST_NETWORK_UP");
    if (mountPoint.isEmpty() || stopNetwork.isEmpty() || restoreNetwork.isEmpty()) {
        QSKIP("Requires a configured, disconnected test drive and commands to interrupt and restore its server.");
    }
    QStandardPaths::setTestModeEnabled(true);
    const auto &network = NetworkLocations::instance();
    NetworkLocations::Drive fixture;
    const auto findFixture = [&] {
        const auto drives = network.drives();
        const auto match = std::find_if(drives.cbegin(), drives.cend(), [&mountPoint](const NetworkLocations::Drive &drive) {
            return drive.saved && drive.path == mountPoint;
        });
        if (match != drives.cend()) {
            fixture = *match;
        }
        return !fixture.id.isEmpty();
    };
    QTRY_VERIFY_WITH_TIMEOUT(findFixture(), 20000);

    WinixExplorerMainWindow window;
    window.openDirectories({ThisPc::url()}, false);
    window.resize(1100, 750);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const auto *container = window.activeViewContainer();
    auto *view = container->findChild<QListView *>(QStringLiteral("thisPcNetworkLocations"));
    QVERIFY(view);
    auto *message = container->findChild<KMessageWidget *>();
    QVERIFY(message);
    const auto row = [view, name = fixture.name()] { return networkRow(view, name); };
    const auto menu = [view, &row](const QString &action = {}) { return networkMenu(view, row(), action); };
    const auto state = [&] {
        return network.state(network.drive(fixture.id));
    };
    using State = NetworkLocations::State;
    const auto connectText = QStringLiteral("Connect");
    const auto disconnectText = QStringLiteral("Disconnect");
    const auto reconnectText = QStringLiteral("Reconnect");

    QCOMPARE(state(), State::New);
    QTRY_VERIFY(row().isValid());
    const auto initial = menu(connectText);
    QVERIFY(initial.contains(connectText));
    QVERIFY(!initial.contains(disconnectText));
    QVERIFY(!initial.contains(reconnectText));
    QTRY_VERIFY_WITH_TIMEOUT(state() == State::Mounted || message->text().contains(QStringLiteral("Could not connect")), 15000);
    QVERIFY2(state() == State::Mounted, qPrintable(message->text()));
    QTRY_VERIFY_WITH_TIMEOUT(network.space(fixture).total > 0, 10000);
    const auto connected = menu();
    QVERIFY(connected.contains(disconnectText));
    QVERIFY(!connected.contains(reconnectText));

    const auto fileName = qEnvironmentVariable("WINIXEXPLORER_TEST_NETWORK_FILE", QStringLiteral("winixexplorer-network-fixture"));
    QFile hold(mountPoint + QLatin1Char('/') + fileName);
    QVERIFY(hold.open(QIODevice::ReadOnly));
    QVERIFY(!hold.readAll().isEmpty());
    QVERIFY(menu(disconnectText).contains(disconnectText));
    QTRY_VERIFY_WITH_TIMEOUT(message->text().contains(QStringLiteral("Could not disconnect")), 15000);
    QCOMPARE(state(), State::Mounted);
    hold.close();

    const auto recover = qScopeGuard([&] {
        QProcess::execute(restoreNetwork, {});
    });
    QCOMPARE(QProcess::execute(stopNetwork, {}), 0);
    // Opening the menu schedules an immediate reachability check, in addition to the periodic check.
    menu();
    QTRY_VERIFY_WITH_TIMEOUT(state() == State::Unavailable || state() == State::Disconnected, 40000);
    const auto unavailable = menu();
    QVERIFY(unavailable.contains(reconnectText));
    QVERIFY(unavailable.contains(disconnectText));
    QCOMPARE(QProcess::execute(restoreNetwork, {}), 0);
    QVERIFY(menu(reconnectText).contains(reconnectText));
    QTRY_COMPARE_WITH_TIMEOUT(state(), State::Mounted, 40000);
    QVERIFY(hold.open(QIODevice::ReadOnly));
    QVERIFY(!hold.readAll().isEmpty());
    hold.close();

    message->setText({});
    QVERIFY(menu(disconnectText).contains(disconnectText));
    QTRY_VERIFY_WITH_TIMEOUT(state() == State::Missing || !message->text().isEmpty(), 20000);
    QVERIFY2(state() == State::Missing, qPrintable(message->text()));
    QTRY_VERIFY(!row().isValid());
    QTRY_VERIFY(DriveLetters::instance().letter(fixture.id).isNull());
}

void ThisPcNavigationTest::networkDriveRemovedAfterRestart()
{
    const auto mountPoint = qEnvironmentVariable("WINIXEXPLORER_TEST_NETWORK_MOUNT");
    if (mountPoint.isEmpty()) {
        QSKIP("Run separately after networkDriveOperations.");
    }
    QStandardPaths::setTestModeEnabled(true);
    auto &network = NetworkLocations::instance();
    network.reloadConfiguration();
    QTest::qWait(1000);
    const auto drives = network.drives();
    QVERIFY(std::none_of(drives.cbegin(), drives.cend(), [&](const NetworkLocations::Drive &drive) { return drive.path == mountPoint; }));
}

void ThisPcNavigationTest::networkShortcutOperations()
{
    const auto name = qEnvironmentVariable("WINIXEXPLORER_TEST_NETWORK_SHORTCUT");
    const auto stopNetwork = qEnvironmentVariable("WINIXEXPLORER_TEST_NETWORK_DOWN");
    const auto restoreNetwork = qEnvironmentVariable("WINIXEXPLORER_TEST_NETWORK_UP");
    if (name.isEmpty() || stopNetwork.isEmpty() || restoreNetwork.isEmpty()) {
        QSKIP("Requires a saved network shortcut and commands to interrupt and restore its server.");
    }
    QStandardPaths::setTestModeEnabled(true);
    auto &network = NetworkLocations::instance();
    const auto &locations = network.locations();
    const auto match = std::find_if(locations.cbegin(), locations.cend(), [&](const NetworkLocations::Location &location) { return location.name == name; });
    QVERIFY(match != locations.cend());
    const auto fixture = *match;

    WinixExplorerMainWindow window;
    window.openDirectories({ThisPc::url()}, false);
    window.resize(1100, 750);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *view = window.activeViewContainer()->findChild<QListView *>(QStringLiteral("thisPcNetworkLocations"));
    QVERIFY(view);
    QTRY_VERIFY(networkRow(view, name).isValid());
    const auto menu = [view, &name](const QString &action = {}) { return networkMenu(view, networkRow(view, name), action); };
    const auto disconnect = QStringLiteral("Disconnect");
    const auto reconnect = QStringLiteral("Reconnect");
    const auto healthy = menu();
    QVERIFY(healthy.contains(disconnect));
    QVERIFY(!healthy.contains(reconnect));
    QTest::qWait(1500);
    const auto recover = qScopeGuard([&] { QProcess::execute(restoreNetwork, {}); });
    QCOMPARE(QProcess::execute(stopNetwork, {}), 0);
    menu();
    QTRY_VERIFY_WITH_TIMEOUT(network.shortcutUnavailable(fixture.id), 45000);
    QVERIFY(menu().contains(reconnect));
    QCOMPARE(QProcess::execute(restoreNetwork, {}), 0);
    QVERIFY(menu(reconnect).contains(reconnect));
    QTRY_VERIFY_WITH_TIMEOUT(!network.shortcutUnavailable(fixture.id), 20000);
    QVERIFY(!menu().contains(reconnect));
    QVERIFY(menu(disconnect).contains(disconnect));
    QTRY_VERIFY(!networkRow(view, name).isValid());
    QVERIFY(!QFile::exists(fixture.filePath));
    QTRY_VERIFY(DriveLetters::instance().letter(fixture.id).isNull());
}

QTEST_MAIN(ThisPcNavigationTest)
#include "thispcnavigationtest.moc"
