// SPDX-License-Identifier: GPL-2.0-or-later
#include "winixexplorermainwindow.h"
#include "winixexplorerviewcontainer.h"
#include "winixexplorer_generalsettings.h"
#include "views/viewproperties.h"
#include "views/winixexplorerview.h"
#include "kitemviews/kfileitemmodel.h"
#include "kitemviews/kitemlistcontainer.h"
#include "kitemviews/kitemlistcontroller.h"
#include "kitemviews/kitemlistview.h"
#include "kitemviews/private/kitemlistheaderwidget.h"
#include "plugins/contextmenuplugin.h"

#include <KActionCollection>
#include <KConfigGroup>
#include <KFileMetaData/UserMetaData>
#include <KLocalizedString>
#include <QFile>
#include <QGraphicsScene>
#include <QGraphicsSceneMouseEvent>
#include <QMenu>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>

class SortDirectionTest : public QObject
{
    Q_OBJECT

    static QList<QByteArray> dateRoles()
    {
        return {"modificationtime", "creationtime", "accesstime", "deletiontime", "imageDateTime"};
    }

    static QAction *action(WinixExplorerMainWindow &window, const char *name)
    {
        return window.actionCollection()->action(QString::fromLatin1(name));
    }

    static QAction *sortCriterion(WinixExplorerMainWindow &window, const QByteArray &role)
    {
        const auto find = [&role](auto &&self, QMenu *menu) -> QAction * {
            for (auto *candidate : menu->actions()) {
                if (candidate->data().toByteArray() == role) {
                    return candidate;
                }
                if (auto *child = candidate->menu()) {
                    if (auto *found = self(self, child)) {
                        return found;
                    }
                }
            }
            return nullptr;
        };
        return find(find, action(window, "sort")->menu());
    }

    static QStringList names(WinixExplorerView *view)
    {
        QStringList result;
        for (const auto &item : view->items()) {
            result.append(item.name());
        }
        return result;
    }

    static void headerClick(WinixExplorerView *view, const QByteArray &role)
    {
        auto *list = view->findChild<KItemListContainer *>()->controller()->view();
        KItemListHeaderWidget *header = nullptr;
        for (auto *item : list->scene()->items()) {
            if ((header = dynamic_cast<KItemListHeaderWidget *>(item))) {
                break;
            }
        }
        QVERIFY(header);
        QVERIFY(header->columns().contains(role));
        qreal x = header->leftPadding() - header->offset();
        for (const auto &column : header->columns()) {
            if (column == role) {
                x += header->columnWidth(column) / 2;
                break;
            }
            x += header->columnWidth(column);
        }
        if (header->layoutDirection() == Qt::RightToLeft) {
            x = header->size().width() - x;
        }
        const QPointF point(x, header->size().height() / 2);
        for (const auto type : {QEvent::GraphicsSceneMousePress, QEvent::GraphicsSceneMouseRelease}) {
            QGraphicsSceneMouseEvent event(type);
            event.setButton(Qt::LeftButton);
            event.setButtons(type == QEvent::GraphicsSceneMousePress ? Qt::LeftButton : Qt::NoButton);
            event.setPos(point);
            event.setScenePos(header->mapToScene(point));
            list->scene()->sendEvent(header, &event);
        }
        QCOMPARE(view->sortRole(), role);
    }

    static void popupClick(WinixExplorerMainWindow &window, const char *command, bool context)
    {
        auto *menu = action(window, "sort")->menu();
        QVERIFY(menu);
        if (context) {
            WinixExplorer::ContextMenu::mark(*menu, window.activeViewContainer()->view()->url().scheme() == QLatin1String("trash")
                                                       ? "A11.sort by" : "A1.sort by");
        } else {
            menu->setProperty(WinixExplorer::ContextMenu::surfaceProperty, {});
        }
        menu->popup(window.mapToGlobal(QPoint(100, 100)));
        QTRY_VERIFY(menu->isVisible());
        auto *target = action(window, command);
        QVERIFY(menu->actions().contains(target));
        QVERIFY(target->isEnabled());
        QVERIFY(!menu->actionGeometry(target).isEmpty());
        QSignalSpy triggered(target, &QAction::triggered);
        menu->setActiveAction(target);
        QTest::keyClick(menu, Qt::Key_Return);
        QTRY_COMPARE(triggered.count(), 1);
        menu->hide();
        QCoreApplication::processEvents();
        const auto order = window.activeViewContainer()->view()->sortOrder();
        QCOMPARE(action(window, "ascending")->isChecked(), order == Qt::AscendingOrder);
        QCOMPARE(action(window, "descending")->isChecked(), order == Qt::DescendingOrder);
    }

private Q_SLOTS:
    void initTestCase()
    {
        QCoreApplication::setApplicationName(QStringLiteral("winixexplorer"));
        KLocalizedString::setApplicationDomain("winixexplorer");
        GeneralSettings::setGlobalViewProps(false);
        GeneralSettings::self()->save();
    }

    void persistence_data()
    {
        QTest::addColumn<bool>("global");
        QTest::newRow("per-folder") << false;
        QTest::newRow("common") << true;
    }

    void persistence()
    {
        QFETCH(bool, global);
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        for (const auto *phase : {"write", "read"}) {
            QProcess child;
            auto env = QProcessEnvironment::systemEnvironment();
            for (const auto *name : {"config", "data", "cache", "state"}) {
                const auto path = directory.filePath(QString::fromLatin1(name));
                QVERIFY(QDir().mkpath(path));
                env.insert(QStringLiteral("XDG_%1_HOME").arg(QString::fromLatin1(name).toUpper()), path);
            }
            env.insert(QStringLiteral("WINIX_SORT_PHASE"), QString::fromLatin1(phase));
            env.insert(QStringLiteral("WINIX_SORT_DIRECTORY"), directory.path());
            env.insert(QStringLiteral("WINIX_SORT_GLOBAL"), global ? QStringLiteral("1") : QStringLiteral("0"));
            child.setProcessEnvironment(env);
            child.start(QCoreApplication::applicationFilePath(), {QStringLiteral("processPreferences")});
            QVERIFY(child.waitForFinished(60000));
            const QByteArray output = child.readAllStandardOutput() + child.readAllStandardError();
            QVERIFY2(child.exitStatus() == QProcess::NormalExit && child.exitCode() == 0, output.constData());
        }
    }

    void processPreferences()
    {
        const auto phase = qEnvironmentVariable("WINIX_SORT_PHASE");
        if (phase.isEmpty()) {
            QSKIP("Run through the separate-process persistence test");
        }
        GeneralSettings::setGlobalViewProps(qEnvironmentVariableIntValue("WINIX_SORT_GLOBAL"));
        GeneralSettings::self()->save();
        const auto url = QUrl::fromLocalFile(qEnvironmentVariable("WINIX_SORT_DIRECTORY"));
        const auto roles = KFileItemModel::rolesInformation();
        if (phase == QLatin1String("write")) {
            ViewProperties props(url);
            props.setSortRole("text");
            props.setSortOrder(Qt::AscendingOrder);
            props.setSortRole("size");
            QCOMPARE(props.sortOrder(), Qt::DescendingOrder);
            for (const auto &role : dateRoles()) {
                props.setSortRole(role);
                QCOMPARE(props.sortOrder(), Qt::DescendingOrder);
                props.setSortOrder(Qt::AscendingOrder);
            }
            for (const auto &role : dateRoles()) {
                props.setSortRole(role);
                QCOMPARE(props.sortOrder(), Qt::AscendingOrder);
            }
            for (int i = 0; i < roles.size(); ++i) {
                props.setSortRole(roles[i].role);
                props.setSortOrder(i % 2 ? Qt::DescendingOrder : Qt::AscendingOrder);
            }
            props.setSortRole("size");
            props.setSortOrder(Qt::AscendingOrder); // Explicit Smallest First survives the new default.
            props.setSortRole("text");
            props.setSortOrder(Qt::DescendingOrder);
        } else {
            ViewProperties props(url);
            QCOMPARE(props.sortRole(), QByteArray("text"));
            QCOMPARE(props.sortOrder(), Qt::DescendingOrder);
            for (int i = roles.size() - 1; i >= 0; --i) {
                const auto role = roles[i].role;
                props.setSortRole(role);
                const auto expected = role == "size" ? Qt::AscendingOrder : role == "text" ? Qt::DescendingOrder
                    : i % 2 ? Qt::DescendingOrder : Qt::AscendingOrder;
                QCOMPARE(props.sortOrder(), expected);
            }
        }
    }

    void legacyAndScope()
    {
        QTemporaryDir directory;
        const auto url = QUrl::fromLocalFile(directory.path());
        // Write an old profile with no per-criterion entries.
        ViewProperties seed(url);
        const QString path = seed.destinationDir(QStringLiteral("local")) + directory.path();
        seed.setAutoSaveEnabled(false);
        QVERIFY(QDir().mkpath(path));
        KConfig config(path + QStringLiteral("/.directory"), KConfig::SimpleConfig);
        auto group = config.group(QStringLiteral("WinixExplorer"));
        group.writeEntry("Version", 4);
        group.writeEntry("Timestamp", QDateTime::currentDateTime().addSecs(1));
        group.writeEntry("SortRole", "size");
        group.writeEntry("SortOrder", int(Qt::AscendingOrder));
        QVERIFY(config.sync());
        {
            ViewProperties props(url);
            QCOMPARE(props.sortOrder(), Qt::AscendingOrder);
            props.setSortRole("text");
            QCOMPARE(props.sortOrder(), Qt::AscendingOrder);
            props.setSortOrder(Qt::DescendingOrder);
            props.setSortRole("size");
            QCOMPARE(props.sortOrder(), Qt::AscendingOrder);
        }
        QTemporaryDir other;
        ViewProperties props(QUrl::fromLocalFile(other.path()));
        props.setSortRole("size");
        QCOMPARE(props.sortOrder(), Qt::DescendingOrder);
        ViewProperties original(url);
        props.setDirProperties(original);
        props.setSortRole("text");
        QCOMPARE(props.sortOrder(), Qt::DescendingOrder);
        props.setSortRole("size");
        QCOMPARE(props.sortOrder(), Qt::AscendingOrder);
    }

    void specialLocations_data()
    {
        QTest::addColumn<QUrl>("url");
        QTest::addColumn<bool>("global");
        for (const auto &url : {QUrl(QStringLiteral("recentlyused:/files")), QUrl(QStringLiteral("timeline:/today")), QUrl(QStringLiteral("trash:/"))}) {
            for (const bool global : {false, true}) {
                QTest::newRow(qPrintable(url.scheme() + QString::number(global))) << url << global;
            }
        }
    }

    void specialLocations()
    {
        QFETCH(QUrl, url);
        QFETCH(bool, global);
        GeneralSettings::setGlobalViewProps(global);
        {
            ViewProperties props(url);
            props.setSortRole("size");
            props.setSortOrder(Qt::AscendingOrder);
            props.setSortRole("text");
            props.setSortOrder(Qt::AscendingOrder);
            props.setSortRole("creationtime");
            props.setSortOrder(Qt::DescendingOrder);
            props.setSortRole("text");
        }
        {
            ViewProperties props(url);
            QCOMPARE(props.sortRole(), QByteArray("text"));
            QCOMPARE(props.sortOrder(), Qt::AscendingOrder);
            props.setSortRole("size");
            QCOMPARE(props.sortOrder(), Qt::AscendingOrder);
            props.setSortRole("creationtime");
            QCOMPARE(props.sortOrder(), Qt::DescendingOrder);
        }
        GeneralSettings::setGlobalViewProps(false);
    }

    void dateMenus_data()
    {
        QTest::addColumn<QByteArray>("role");
        QTest::addColumn<int>("mode");
        for (const auto &role : dateRoles()) {
            for (const auto mode : {WinixExplorerView::DetailsView, WinixExplorerView::ExplorerDetailsView}) {
                QTest::newRow(qPrintable(QString::fromLatin1(role) + QString::number(int(mode)))) << role << int(mode);
            }
        }
    }

    void dateMenus()
    {
        QFETCH(QByteArray, role);
        QFETCH(int, mode);
        QTemporaryDir directory;
        const bool trash = role == "deletiontime";
        const QUrl url = trash ? QUrl(QStringLiteral("trash:/")) : QUrl::fromLocalFile(directory.path());
        if (trash) {
            ViewProperties seed(url);
            seed.setAutoSaveEnabled(false);
            // Only the private test profile's preferences; no Trash items are changed.
            QVERIFY(QDir(seed.destinationDir(QStringLiteral("trash"))).removeRecursively());
        } else {
            int index = 0;
            for (const auto *name : {"Alpha.txt", "Zulu.txt"}) {
                QFile file(directory.filePath(QString::fromLatin1(name)));
                QVERIFY(file.open(QIODevice::WriteOnly));
                QCOMPARE(file.write("x"), 1);
                QVERIFY(file.flush());
                QVERIFY(file.setFileTime(QDateTime::fromSecsSinceEpoch(1'600'000'000 + index++ * 1000, Qt::UTC), QFileDevice::FileModificationTime));
            }
        }
        WinixExplorerMainWindow window;
        window.resize(1200, 700);
        window.openDirectories({url}, false);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *view = window.activeViewContainer()->view();
        view->setViewMode(static_cast<WinixExplorerView::Mode>(mode));
        view->setVisibleRoles({"text", role});
        if (!trash) {
            QTRY_COMPARE(view->itemsCount(), 2);
        }
        auto *criterion = sortCriterion(window, role);
        QVERIFY(criterion && criterion->isEnabled());
        criterion->trigger(); // Also exercises Date Photographed in the native Image submenu.
        QCOMPARE(view->sortRole(), role);
        QCOMPARE(view->sortOrder(), Qt::DescendingOrder);
        if (role == "modificationtime") {
            QCOMPARE(names(view), (QStringList{"Zulu.txt", "Alpha.txt"}));
        }
        auto *menu = action(window, "sort")->menu();
        auto *newest = action(window, "descending");
        auto *oldest = action(window, "ascending");
        QCOMPARE(newest->text().remove(u'&'), QStringLiteral("Newest First"));
        QCOMPARE(oldest->text().remove(u'&'), QStringLiteral("Oldest First"));
        QVERIFY(newest->isChecked());
        WinixExplorer::ContextMenu::mark(*menu, trash ? "A11.sort by" : "A1.sort by");
        menu->popup(window.mapToGlobal(QPoint(100, 100)));
        QTRY_VERIFY(menu->isVisible());
        QVERIFY(menu->actions().indexOf(newest) < menu->actions().indexOf(oldest));
        const auto shots = qEnvironmentVariable("WINIX_SORT_SHOTS");
        if (!shots.isEmpty()) {
            QDir().mkpath(shots);
            QTest::qWait(50);
            QVERIFY(menu->grab().save(shots + QStringLiteral("/date-%1-%2.png").arg(QString::fromLatin1(role)).arg(mode)));
        }
        menu->hide();
        QCoreApplication::processEvents();
        popupClick(window, "ascending", true);
        QCOMPARE(view->sortOrder(), Qt::AscendingOrder);
        if (role == "modificationtime") {
            QCOMPARE(names(view), (QStringList{"Alpha.txt", "Zulu.txt"}));
        }
        popupClick(window, "sort_by_text", false);
        QCOMPARE(view->sortOrder(), Qt::AscendingOrder);
        headerClick(view, role);
        QCOMPARE(view->sortOrder(), Qt::AscendingOrder);
        headerClick(view, role);
        QCOMPARE(view->sortOrder(), Qt::DescendingOrder);
        popupClick(window, "ascending", false);
        QCOMPARE(view->sortOrder(), Qt::AscendingOrder);
        QVERIFY(menu->actions().indexOf(newest) < menu->actions().indexOf(oldest));
        WinixExplorerMainWindow reopened;
        reopened.openDirectories({url}, false);
        auto *again = reopened.activeViewContainer()->view();
        QCOMPARE(again->sortRole(), role);
        QCOMPARE(again->sortOrder(), Qt::AscendingOrder);
        action(reopened, "sort_by_text")->trigger();
        auto *restoredCriterion = sortCriterion(reopened, role);
        QVERIFY(restoredCriterion);
        restoredCriterion->trigger();
        QCOMPARE(again->sortOrder(), Qt::AscendingOrder);
    }

    void surfaces_data()
    {
        QTest::addColumn<int>("mode");
        QTest::addColumn<bool>("rtl");
        for (const auto mode : {WinixExplorerView::DetailsView, WinixExplorerView::ExplorerDetailsView}) {
            for (const bool rtl : {false, true}) {
                QTest::newRow(qPrintable(QStringLiteral("%1-%2").arg(int(mode)).arg(rtl))) << int(mode) << rtl;
            }
        }
    }

    void surfaces()
    {
        QFETCH(int, mode);
        QFETCH(bool, rtl);
        QTemporaryDir directory;
        const auto url = QUrl::fromLocalFile(directory.path());
        const QList<QPair<QString, int>> files{{"Alpha.txt", 1}, {"Mid.txt", 100}, {"Zulu.txt", 10}};
        for (const auto &[name, size] : files) {
            QFile file(directory.filePath(name));
            QVERIFY(file.open(QIODevice::WriteOnly));
            QCOMPARE(file.write(QByteArray(size, 'x')), size);
        }
        {
            ViewProperties props(url);
            props.setViewMode(static_cast<WinixExplorerView::Mode>(mode));
            props.setVisibleRoles({"text", "size", "modificationtime"});
        }
        WinixExplorerMainWindow window;
        window.setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        window.resize(1200, 700);
        window.openDirectories({url}, false);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *view = window.activeViewContainer()->view();
        QTRY_COMPARE(view->itemsCount(), 3);
        QCOMPARE(names(view), (QStringList{"Alpha.txt", "Mid.txt", "Zulu.txt"}));
        // The Ribbon button shares the exact native action/menu used by Context Menu.
        if (qEnvironmentVariableIsSet("WINIX_SORT_RIBBON")) {
            QTRY_VERIFY(window.findChild<QToolButton *>(QStringLiteral("sort")));
            QCOMPARE(window.findChild<QToolButton *>(QStringLiteral("sort"))->menu(), action(window, "sort")->menu());
        }
        popupClick(window, "sort_by_size", false);
        QCOMPARE(view->sortRole(), QByteArray("size"));
        QCOMPARE(view->sortOrder(), Qt::DescendingOrder);
        QCOMPARE(names(view), (QStringList{"Mid.txt", "Zulu.txt", "Alpha.txt"}));
        auto *menu = action(window, "sort")->menu();
        QVERIFY(menu->actions().indexOf(action(window, "descending")) < menu->actions().indexOf(action(window, "ascending")));
        QVERIFY(action(window, "descending")->text().contains(QStringLiteral("Largest")));
        popupClick(window, "ascending", true);
        QCOMPARE(view->sortOrder(), Qt::AscendingOrder);
        QCOMPARE(names(view), (QStringList{"Alpha.txt", "Zulu.txt", "Mid.txt"}));
        headerClick(view, "text");
        QCOMPARE(view->sortOrder(), Qt::AscendingOrder);
        headerClick(view, "text");
        QCOMPARE(view->sortOrder(), Qt::DescendingOrder);
        popupClick(window, "sort_by_size", true);
        QCOMPARE(view->sortOrder(), Qt::AscendingOrder);
        popupClick(window, "descending", false);
        headerClick(view, "text");
        QCOMPARE(view->sortOrder(), Qt::DescendingOrder);
        headerClick(view, "text");
        QCOMPARE(view->sortOrder(), Qt::AscendingOrder);
        headerClick(view, "size");
        QCOMPARE(view->sortOrder(), Qt::DescendingOrder);
        headerClick(view, "size");
        QCOMPARE(view->sortOrder(), Qt::AscendingOrder);
        popupClick(window, "sort_by_text", false);
        QCOMPARE(view->sortOrder(), Qt::AscendingOrder);
        popupClick(window, "sort_by_size", true);
        QCOMPARE(view->sortOrder(), Qt::AscendingOrder);
        const auto shots = qEnvironmentVariable("WINIX_SORT_SHOTS");
        if (!shots.isEmpty()) {
            QDir().mkpath(shots);
            WinixExplorer::ContextMenu::mark(*menu, "A1.sort by");
            menu->popup(window.mapToGlobal(QPoint(100, 100)));
            QTest::qWait(100);
            QVERIFY(menu->actions().indexOf(action(window, "descending")) < menu->actions().indexOf(action(window, "ascending")));
            menu->grab().save(shots + QStringLiteral("/size-%1-%2.png").arg(mode).arg(rtl));
            menu->hide();
        }
        // A new window reloads the same direction preferences from disk.
        WinixExplorerMainWindow reopened;
        reopened.openDirectories({url}, false);
        auto *again = reopened.activeViewContainer()->view();
        QTRY_COMPARE(again->itemsCount(), 3);
        QCOMPARE(again->sortRole(), QByteArray("size"));
        QCOMPARE(again->sortOrder(), Qt::AscendingOrder);
        action(reopened, "sort_by_text")->trigger();
        QCOMPARE(again->sortOrder(), Qt::AscendingOrder);
        action(reopened, "sort_by_size")->trigger();
        QCOMPARE(again->sortOrder(), Qt::AscendingOrder);
    }
};

QTEST_MAIN(SortDirectionTest)
#include "sortdirectiontest.moc"
