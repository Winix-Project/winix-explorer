// SPDX-License-Identifier: GPL-2.0-or-later

#include "kitemviews/kfileitemlistwidget.h"
#include "kitemviews/kfileitemmodel.h"
#include "kitemviews/kitemlistcontainer.h"
#include "kitemviews/kitemlistcontroller.h"
#include "kitemviews/kitemlistselectionmanager.h"
#include "kitemviews/kitemlistview.h"
#include "plugins/explorerexperiencehost.h"
#include "views/winixexplorerview.h"
#include "views/zoomlevelinfo.h"

#include <QDir>
#include <QFile>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QPainter>
#include <QStandardPaths>
#include <QStyleFactory>
#include <QTemporaryDir>
#include <QTest>

class IconSelectionTest : public QObject
{
    Q_OBJECT

    static QPalette palette(bool dark)
    {
        auto result = QApplication::palette();
        for (auto group : {QPalette::Active, QPalette::Inactive}) {
            result.setColor(group, QPalette::Base, dark ? QColor(24, 24, 24) : QColor(255, 255, 255));
            result.setColor(group, QPalette::Window, result.color(group, QPalette::Base));
            result.setColor(group, QPalette::Text, dark ? Qt::white : Qt::black);
            result.setColor(group, QPalette::Highlight, group == QPalette::Active ? QColor(61, 114, 168) : QColor(91, 102, 113));
            result.setColor(group, QPalette::HighlightedText, Qt::white);
        }
        return result;
    }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(!qEnvironmentVariableIsSet("WINIX_ICON_SELECTION_TEST_PROFILE"));
        if (auto *breeze = QStyleFactory::create(QStringLiteral("breeze"))) {
            QApplication::setStyle(breeze);
        }
        QCOMPARE(WinixExplorer::ExplorerExperience::usesFullIconSelection(), qEnvironmentVariableIsSet("WINIX_EXPECT_FULL_ICON_SELECTION"));
    }

    void renderedSelection_data()
    {
        QTest::addColumn<int>("iconSize");
        QTest::addColumn<bool>("dark");
        QTest::addColumn<bool>("focused");
        QTest::addColumn<bool>("rtl");
        QTest::addColumn<bool>("checkBoxes");
        for (int size : {16, 48, 96, 256}) {
            for (bool dark : {false, true}) {
                for (bool focused : {false, true}) {
                    for (bool rtl : {false, true}) {
                        for (bool boxes : {false, true}) {
                            QTest::newRow(qPrintable(QStringLiteral("%1-dark-%2-focus-%3-rtl-%4-boxes-%5").arg(size).arg(dark).arg(focused).arg(rtl).arg(boxes)))
                                << size << dark << focused << rtl << boxes;
                        }
                    }
                }
            }
        }
    }

    void renderedSelection()
    {
        QFETCH(int, iconSize);
        QFETCH(bool, dark);
        QFETCH(bool, focused);
        QFETCH(bool, rtl);
        QFETCH(bool, checkBoxes);
        const bool full = WinixExplorer::ExplorerExperience::usesFullIconSelection();
        QWidget window;
        QGraphicsScene scene;
        QGraphicsView graphics(&scene, &window);
        window.resize(600, 600);
        window.setFocusPolicy(Qt::StrongFocus);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        if (focused) {
            window.setFocus();
        } else {
            window.clearFocus();
        }
        QCOMPARE(window.hasFocus(), focused);
        KFileItemListWidgetInformant informant;
        auto *item = new KFileItemListWidget(&informant, nullptr);
        scene.addItem(item);
        item->setIndex(0);
        item->setLayout(KStandardItemListWidget::IconsLayout);
        item->setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        KItemListStyleOption option;
        option.font = QApplication::font();
        option.fontMetrics = QFontMetrics(option.font);
        option.palette = palette(dark);
        option.padding = 4;
        option.iconSize = iconSize;
        option.maxTextLines = 3;
        option.maxTextWidth = 260;
        option.itemCheckBoxes = checkBoxes;
        item->setStyleOption(option);
        item->setIconSize(iconSize);
        item->resize(qMax(160, iconSize + 24), iconSize + 88);
        item->setVisibleRoles({"text"});
        const QColor iconColor(209, 137, 39);
        QPixmap preview(iconSize, iconSize);
        preview.fill(iconColor);
        item->setData({{"text", QStringLiteral("Long document name with several words ملف طويل.txt")}, {"iconPixmap", preview}});
        const auto draw = [&] {
            QImage image(item->size().toSize(), QImage::Format_ARGB32_Premultiplied);
            image.fill(option.palette.color(QPalette::Base));
            QPainter painter(&image);
            item->paint(&painter, nullptr, &window);
            return image;
        };
        const auto plain = draw();
        const auto icon = item->iconRect();
        const QPoint center = icon.center().toPoint();
        QCOMPARE(plain.pixelColor(center), iconColor);
        item->setSelected(true);
        const auto selected = draw();
        QCOMPARE(item->selectionRect(), full || checkBoxes ? item->rect() : item->textRect());
        // The side margin beside the icon was the missing part of the highlight.
        const QPoint margin(2, icon.center().y());
        QCOMPARE(plain.pixelColor(margin), option.palette.color(QPalette::Base));
        QCOMPARE(selected.pixelColor(margin) != plain.pixelColor(margin), full || checkBoxes);
        if (full) {
            QCOMPARE(selected.pixelColor(center), iconColor);
            QVERIFY(item->selectionRect().contains(icon));
            QVERIFY(item->selectionRect().contains(item->textRect()));
            // Every opaque preview pixel retains its color, including active selection.
            for (int y = icon.top() + 2; y < icon.bottom() - 2; ++y) {
                for (int x = icon.left() + 2; x < icon.right() - 2; ++x) {
                    QCOMPARE(selected.pixelColor(x, y), plain.pixelColor(x, y));
                }
            }
            item->setHovered(true);
            QTest::qWait(220);
            QCOMPARE(draw().pixelColor(center), iconColor);
        } else {
            QVERIFY(selected.pixelColor(center) != iconColor);
        }
        item->setHovered(false);
        QTest::qWait(220);
        item->setSelected(false);
        QCOMPARE(draw(), plain);
    }

    void viewInteraction_data()
    {
        QTest::addColumn<int>("mode");
        QTest::addColumn<int>("iconSize");
        QTest::addColumn<bool>("dark");
        for (int mode = WinixExplorerView::IconsView; mode <= WinixExplorerView::ContentView; ++mode) {
            const QList<int> sizes = mode == WinixExplorerView::IconsView ? QList<int>{16, 48, 96, 256} : QList<int>{32};
            for (int size : sizes) {
                for (bool dark : {false, true}) {
                    QTest::newRow(qPrintable(QStringLiteral("mode-%1-size-%2-dark-%3").arg(mode).arg(size).arg(dark))) << mode << size << dark;
                }
            }
        }
    }

    void viewInteraction()
    {
        QFETCH(int, mode);
        QFETCH(int, iconSize);
        QFETCH(bool, dark);
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QVERIFY(QDir(directory.path()).mkdir(QStringLiteral("Folder with a long name مجلد تجريبي")));
        QFile file(directory.filePath(QStringLiteral("Long text document with several words ملف تجريبي.txt")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("fixture\n");
        file.close();
        QImage preview(160, 100, QImage::Format_RGB32);
        preview.fill(QColor(200, 110, 35));
        QVERIFY(preview.save(directory.filePath(QStringLiteral("Picture preview.png"))));
        WinixExplorerView view(QUrl::fromLocalFile(directory.path()), nullptr);
        view.setPalette(palette(dark));
        view.resize(1100, 650);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QTRY_COMPARE(view.itemsCount(), 3);
        view.setViewMode(static_cast<WinixExplorerView::Mode>(mode));
        view.setZoomLevel(ZoomLevelInfo::zoomLevelForIconSize(QSize(iconSize, iconSize)));
        auto *container = view.findChild<KItemListContainer *>();
        QVERIFY(container);
        auto *controller = container->controller();
        auto *itemView = controller->view();
        auto *graphics = container->findChild<QGraphicsView *>();
        QVERIFY(graphics);
        graphics->setPalette(palette(dark));
        itemView->setPalette(palette(dark));
        const auto styleOption = itemView->styleOption();
        QCOMPARE(styleOption.palette.color(QPalette::Base), palette(dark).color(QPalette::Base));
        QTRY_VERIFY(!itemView->itemContextRect(2).isEmpty());
        const auto widgetAt = [&](int index) -> KFileItemListWidget * {
            for (auto *graphicsItem : graphics->scene()->items()) {
                auto *item = dynamic_cast<KFileItemListWidget *>(graphicsItem);
                if (item && item->index() == index) {
                    return item;
                }
            }
            return nullptr;
        };
        QTRY_VERIFY(widgetAt(0) && widgetAt(1) && widgetAt(2));
        // Let layout/zoom animations settle before clicking or capturing the view.
        QTRY_COMPARE(widgetAt(0)->pos(), itemView->itemRect(0).topLeft());
        QTRY_COMPARE(widgetAt(1)->pos(), itemView->itemRect(1).topLeft());
        QTRY_COMPARE(widgetAt(2)->pos(), itemView->itemRect(2).topLeft());
        QTRY_COMPARE(widgetAt(0)->iconSize(), iconSize);
        QTRY_COMPARE(widgetAt(1)->iconSize(), iconSize);
        QTRY_COMPARE(widgetAt(2)->iconSize(), iconSize);
        QTRY_VERIFY(!widgetAt(0)->iconRect().isEmpty());
        const auto point = [&](int index) { return graphics->mapFromScene(widgetAt(index)->mapToScene(widgetAt(index)->iconRect().center())); };
        QTest::mouseClick(graphics->viewport(), Qt::LeftButton, Qt::NoModifier, point(0));
        QTRY_COMPARE(view.selectedItemsCount(), 1);
        QTest::mouseClick(graphics->viewport(), Qt::LeftButton, Qt::ControlModifier, point(1));
        QTRY_COMPARE(view.selectedItemsCount(), 2);
        const bool full = WinixExplorer::ExplorerExperience::usesFullIconSelection();
        for (auto *graphicsItem : graphics->scene()->items()) {
            if (auto *item = dynamic_cast<KFileItemListWidget *>(graphicsItem)) {
                if (mode == WinixExplorerView::IconsView) {
                    QCOMPARE(item->selectionRect(), full || styleOption.itemCheckBoxes ? item->rect() : item->textRect());
                } else if (mode == WinixExplorerView::TilesView || mode == WinixExplorerView::ContentView) {
                    QCOMPARE(item->selectionRect(), item->rect());
                } else if (!styleOption.itemCheckBoxes && !item->highlightEntireRow()) {
                    const int padding = styleOption.padding;
                    QCOMPARE(item->selectionRect(), item->iconRect().adjusted(-padding, -padding, padding, padding) | item->textRect());
                }
            }
        }
        const auto shots = qEnvironmentVariable("WINIX_ICON_SELECTION_SHOTS");
        if (!shots.isEmpty()) {
            // WinixExplorerView refreshes its viewport from the desktop color scheme
            // on focus changes. Keep capture palettes independent of that scheme.
            graphics->setBackgroundBrush(palette(dark).brush(QPalette::Base));
            for (auto *graphicsItem : graphics->scene()->items()) {
                if (auto *item = dynamic_cast<KFileItemListWidget *>(graphicsItem)) {
                    auto captureOption = item->styleOption();
                    captureOption.palette = palette(dark);
                    item->setStyleOption(captureOption);
                }
            }
            QDir().mkpath(shots);
            const auto capture = view.grab();
            QCOMPARE(capture.toImage().pixelColor(capture.width() - 50, capture.height() - 50), palette(dark).color(QPalette::Base));
            QVERIFY(capture.save(shots + QStringLiteral("/mode-%1-size-%2-%3.png").arg(mode).arg(iconSize).arg(dark ? "dark" : "light")));
        }
        if (full && mode == WinixExplorerView::IconsView) {
            auto *first = widgetAt(0);
            const QPointF margin(2, first->iconRect().center().y());
            QVERIFY(!first->iconRect().contains(margin));
            QVERIFY(!first->textRect().contains(margin));
            const QPoint click = graphics->mapFromScene(first->mapToScene(margin));
            QTest::mouseClick(graphics->viewport(), Qt::LeftButton, Qt::NoModifier, click);
            QTRY_COMPARE(view.selectedItemsCount(), 1);
            QVERIFY(controller->selectionManager()->isSelected(0));
        }
        // Range selection, Select All, blank clicks and keyboard navigation.
        QTest::mouseClick(graphics->viewport(), Qt::LeftButton, Qt::ShiftModifier, point(2));
        QVERIFY(view.selectedItemsCount() >= 2);
        view.selectAll();
        QTRY_COMPARE(view.selectedItemsCount(), 3);
        QTest::mouseClick(graphics->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(graphics->viewport()->width() - 20, graphics->viewport()->height() - 20));
        QTRY_COMPARE(view.selectedItemsCount(), 0);
        QTest::keyClick(graphics->viewport(), Qt::Key_Home);
        QTRY_COMPARE(view.selectedItemsCount(), 1);
    }
};

QTEST_MAIN(IconSelectionTest)
#include "iconselectiontest.moc"
