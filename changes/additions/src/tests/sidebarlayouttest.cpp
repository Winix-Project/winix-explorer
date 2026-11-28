// SPDX-License-Identifier: GPL-2.0-or-later
#include "panels/places/kio/kfileplacesview.h"
#include "panels/places/kio/kfileplacesview_p.h"
#include "panels/places/placespanel.h"
#include "winixexplorermainwindow.h"
#include "winixexplorerplacesmodelsingleton.h"
#include <KActionCollection>
#include <KConfigGroup>
#include <KCoreDirLister>
#include <KFilePlacesModel>
#include <KLocalizedString>
#include <KSharedConfig>
#include <QDockWidget>
#include <QPainter>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using namespace WinixExplorerSidebar;

class SidebarLayoutTest : public QObject
{
    Q_OBJECT
    static QModelIndex firstHeader(KFilePlacesView &view)
    {
        auto *delegate = qobject_cast<KFilePlacesViewDelegate *>(view.itemDelegate());
        for (int row = 0; row < view.model()->rowCount(); ++row) {
            const auto index = view.model()->index(row, 0);
            if (!view.isRowHidden(row) && delegate->indexIsSectionHeader(index)) {
                return index;
            }
        }
        return {};
    }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        KLocalizedString::setApplicationDomain("winixexplorer");
    }
    void cleanup()
    {
        KConfigGroup(KSharedConfig::openConfig(), "WinixExplorer Sidebar").deleteGroup();
        KSharedConfig::openConfig()->sync();
        qApp->setProperty("winix.colors.mode", QVariant());
        qApp->setProperty("winix.colors.tokens", QVariant());
    }
    void cleanupTestCase()
    {
        // The singleton outlives QApplication. Finish its asynchronous test
        // listings while the application and KJob event-loop lockers exist.
        auto *model = WinixExplorerPlacesModelSingleton::instance().placesModel();
        for (auto *lister : model->findChildren<KCoreDirLister *>()) {
            lister->stop();
        }
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
    void headerClickAndKeyboard_data()
    {
        QTest::addColumn<Qt::LayoutDirection>("direction");
        QTest::newRow("ltr") << Qt::LeftToRight;
        QTest::newRow("rtl") << Qt::RightToLeft;
    }
    void headerClickAndKeyboard()
    {
        QFETCH(Qt::LayoutDirection, direction);
        KFilePlacesModel model;
        KFilePlacesView view;
        view.setLayoutDirection(direction);
        view.setModel(&model);
        view.setAutoResizeItemsEnabled(false);
        view.resize(330, 800);
        view.show();
        const auto header = firstHeader(view);
        QVERIFY(header.isValid());
        auto *delegate = qobject_cast<KFilePlacesViewDelegate *>(view.itemDelegate());
        QSignalSpy activated(&view, &KFilePlacesView::placeActivated);
        const int expandedHeight = view.visualRect(header).height();
        const auto click = [&] {
            const auto rect = view.visualRect(header);
            QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(rect.left() + 12, rect.top() + 8));
        };
        click();
        QVERIFY(view.isGroupCollapsed(header));
        QCOMPARE(view.visualRect(header).height(), delegate->sectionHeaderHeight(header));
        QVERIFY(view.visualRect(header).height() < expandedHeight);
        const auto group = header.data(KFilePlacesModel::GroupRole);
        for (int row = header.row() + 1; row < view.model()->rowCount(); ++row) {
            if (view.model()->index(row, 0).data(KFilePlacesModel::GroupRole) == group) {
                QVERIFY(view.isRowHidden(row));
            }
        }
        QCOMPARE(activated.count(), 0);
        // Header middle clicks never open the underlying first bookmark.
        QSignalSpy tabs(&view, &KFilePlacesView::tabRequested);
        QTest::mouseClick(view.viewport(), Qt::MiddleButton, Qt::NoModifier, view.visualRect(header).topLeft() + QPoint(12, 8));
        QVERIFY(view.isGroupCollapsed(header));
        QCOMPARE(tabs.count(), 0);
        click();
        QVERIFY(!view.isGroupCollapsed(header));
        QCOMPARE(view.visualRect(header).height(), expandedHeight);
        view.setCurrentIndex(header);
        QTest::keyClick(&view, direction == Qt::LeftToRight ? Qt::Key_Left : Qt::Key_Right);
        QVERIFY(view.isGroupCollapsed(header));
        QTest::keyClick(&view, direction == Qt::LeftToRight ? Qt::Key_Right : Qt::Key_Left);
        QVERIFY(!view.isGroupCollapsed(header));
        QTest::keyClick(&view, direction == Qt::LeftToRight ? Qt::Key_Left : Qt::Key_Right);
        QTest::keyClick(&view, Qt::Key_Return);
        QVERIFY(!view.isGroupCollapsed(header));
        QCOMPARE(activated.count(), 0);
    }
    void persistenceAndUpdates()
    {
        KFilePlacesModel model;
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        KFilePlacesView view;
        view.setModel(&model);
        const auto header = firstHeader(view);
        QVERIFY(header.isValid());
        view.setGroupCollapsed(header, true);
        const auto group = header.data(KFilePlacesModel::GroupRole);
        model.addPlace("New local place", QUrl::fromLocalFile(directory.path()), "folder");
        QCoreApplication::processEvents();
        QVERIFY(view.isGroupCollapsed(header));
        view.setUrl(header.data(KFilePlacesModel::UrlRole).toUrl());
        int visible = 0;
        for (int row = 0; row < view.model()->rowCount(); ++row) {
            const auto index = view.model()->index(row, 0);
            if (index.data(KFilePlacesModel::GroupRole) == group && !view.isRowHidden(row)) {
                ++visible;
            }
        }
        QCOMPARE(visible, 1);
        KFilePlacesView reopened;
        reopened.setModel(&model);
        const auto reopenedHeader = firstHeader(reopened);
        QVERIFY(reopened.isGroupCollapsed(reopenedHeader));
        // Hiding a section is independent from collapsing it.
        model.setGroupHidden(KFilePlacesModel::PlacesType, true);
        QCoreApplication::processEvents();
        model.setGroupHidden(KFilePlacesModel::PlacesType, false);
        QCoreApplication::processEvents();
        QVERIFY(view.isGroupCollapsed(firstHeader(view)));
        view.setGroupCollapsed(firstHeader(view), false);
        QVERIFY(!view.isGroupCollapsed(firstHeader(view)));
    }
    void colorsAndGutter()
    {
        qApp->setProperty("winix.colors.mode", "Dark");
        qApp->setProperty("winix.colors.tokens", QVariantMap{{"sidebar.groupText", QColor("#eeeeee")}, {"sidebar.text", QColor("#e2e2e2")}});
        KFilePlacesModel model;
        KFilePlacesView view;
        view.setAutoResizeItemsEnabled(false);
        view.setModel(&model);
        view.resize(330, 800);
        view.show();
        const auto header = firstHeader(view);
        QVERIFY(header.isValid());
        QStyleOptionViewItem option;
        option.initFrom(&view);
        option.font.setPixelSize(18);
        option.fontMetrics = QFontMetrics(option.font);
        option.rect = QRect(0, 0, 300, 100);
        for (const auto direction : {Qt::LeftToRight, Qt::RightToLeft}) {
            option.direction = direction;
            QImage rendered(300, 100, QImage::Format_RGB32);
            rendered.fill(QColor("#141414"));
            QPainter painter(&rendered);
            view.itemDelegate()->paint(&painter, option, header);
            painter.end();
            int headings = 0, items = 0;
            for (int y = 0; y < rendered.height(); ++y) {
                for (int x = 0; x < rendered.width(); ++x) {
                    headings += rendered.pixelColor(x, y) == QColor("#eeeeee");
                    items += rendered.pixelColor(x, y) == QColor("#e2e2e2");
                }
            }
            QVERIFY(headings > 10);
            QVERIFY(items > 10);
        }
        PlacesPanel panel(nullptr);
        panel.resize(330, 800);
        panel.show();
        // The entire 26-pixel item gutter is paintable, including chevrons.
        QCOMPARE(panel.viewport()->geometry().left(), 0);
    }
    void chevronPositionAndState_data()
    {
        QTest::addColumn<bool>("dark");
        QTest::addColumn<Qt::LayoutDirection>("direction");
        QTest::newRow("dark-ltr") << true << Qt::LeftToRight;
        QTest::newRow("dark-rtl") << true << Qt::RightToLeft;
        QTest::newRow("system-ltr") << false << Qt::LeftToRight;
        QTest::newRow("system-rtl") << false << Qt::RightToLeft;
    }
    void chevronPositionAndState()
    {
        QFETCH(bool, dark);
        QFETCH(Qt::LayoutDirection, direction);
        qApp->setProperty("winix.colors.mode", dark ? "Dark" : "System");
        qApp->setProperty("winix.colors.tokens", QVariantMap{{"sidebar.groupText", QColor("#eeeeee")}, {"sidebar.text", QColor("#e2e2e2")}});
        KFilePlacesModel model;
        KFilePlacesView view;
        view.setLayoutDirection(direction);
        view.setAutoResizeItemsEnabled(false);
        view.setModel(&model);
        view.resize(300, 800);
        view.show();
        const auto header = firstHeader(view);
        QVERIFY(header.isValid());
        auto *delegate = qobject_cast<KFilePlacesViewDelegate *>(view.itemDelegate());
        QStyleOptionViewItem option;
        option.initFrom(&view);
        option.direction = direction;
        option.rect = QRect(0, 0, 300, 100);
        const QColor background(dark ? "#141414" : "#ffffff");
        option.palette.setColor(QPalette::Text, dark ? QColor("#eaeaea") : QColor("#232629"));
        option.palette.setColor(QPalette::Window, background);
        const int height = delegate->sectionHeaderHeight(header);
        const bool ltr = direction == Qt::LeftToRight;
        for (const int scale : {1, 2}) {
            const QRect arrowArea((ltr ? 8 : 276) * scale, 0, 16 * scale, height * scale);
            const QRect labelArea((ltr ? 26 : 132) * scale, 0, 142 * scale, height * scale);
            const QRect oppositeArea((ltr ? 284 : 0) * scale, 0, 16 * scale, height * scale);
            const auto render = [&](bool collapsed, bool hovered) {
                view.setGroupCollapsed(header, collapsed);
                option.state.setFlag(QStyle::State_MouseOver, hovered);
                QImage result(300 * scale, 100 * scale, QImage::Format_RGB32);
                result.setDevicePixelRatio(scale);
                result.fill(background);
                QPainter painter(&result);
                delegate->paint(&painter, option, header);
                painter.end();
                return result;
            };
            const auto ink = [&](const QImage &image, const QRect &area) {
                int count = 0;
                for (int y = area.top(); y <= area.bottom(); ++y) {
                    for (int x = area.left(); x <= area.right(); ++x) {
                        count += image.pixelColor(x, y) != background;
                    }
                }
                return count;
            };
            const QImage expanded = render(false, false);
            const QImage collapsed = render(true, false);
            // Both state icons are visible before the text without hovering.
            QVERIFY(ink(expanded, arrowArea) > 8 * scale);
            QVERIFY(ink(collapsed, arrowArea) > 8 * scale);
            QVERIFY(ink(expanded, labelArea) > 10 * scale);
            QCOMPARE(ink(expanded, oppositeArea), 0);
            QVERIFY(expanded.copy(arrowArea) != collapsed.copy(arrowArea));
            QCOMPARE(expanded.copy(arrowArea), render(false, true).copy(arrowArea));
            QCOMPARE(collapsed.copy(arrowArea), render(true, true).copy(arrowArea));
            const QString output = qEnvironmentVariable("WINIX_COLOR_SHOTS");
            if (!output.isEmpty()) {
                QDir().mkpath(output);
                const QString prefix = output + QStringLiteral("/chevron-%1-%2-%3x")
                    .arg(dark ? "dark" : "system", ltr ? "ltr" : "rtl").arg(scale);
                QVERIFY(expanded.save(prefix + "-expanded.png"));
                QVERIFY(collapsed.save(prefix + "-collapsed.png"));
            }
        }
    }
    void foldersUnavailable()
    {
        QMainWindow legacy;
        auto *oldFolders = new QDockWidget("Folders", &legacy);
        oldFolders->setObjectName("foldersDock");
        legacy.addDockWidget(Qt::LeftDockWidgetArea, oldFolders);
        WinixExplorerMainWindow window;
        QVERIFY(!window.findChild<QDockWidget *>("foldersDock"));
        QVERIFY(!window.actionCollection()->action("show_folders_panel"));
        window.restoreState(legacy.saveState());
        QVERIFY(!window.findChild<QDockWidget *>("foldersDock"));
        for (auto *action : window.actionCollection()->actions()) {
            QVERIFY(!action->shortcuts().contains(QKeySequence(Qt::Key_F7)));
        }
    }
};

QTEST_MAIN(SidebarLayoutTest)
#include "sidebarlayouttest.moc"
