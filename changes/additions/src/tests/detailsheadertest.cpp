// SPDX-License-Identifier: GPL-2.0-or-later
#include "views/winixexplorerview.h"
#include "views/viewproperties.h"
#include "winixexplorer_explorerdetailsmodesettings.h"
#include "views/winixexploreritemlistview.h"
#include "kitemviews/kfileitemmodel.h"
#include "kitemviews/kstandarditemlistwidget.h"
#include "kitemviews/kitemlistcontainer.h"
#include "kitemviews/kitemlistcontroller.h"
#include "kitemviews/kitemlistheader.h"
#include "kitemviews/kitemlistselectionmanager.h"
#include "kitemviews/kitemlistview.h"
#include "kitemviews/private/kitemlistheaderwidget.h"
#include "winixexplorer_detailsmodesettings.h"
#include "winixexplorer_generalsettings.h"

#include <QDir>
#include <QFile>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QScrollBar>
#include <QtTest/qtestwheel.h>
#include <QStyleOption>
#include "plugins/experiencecolors.h"
#include "plugins/explorerexperiencehost.h"
#include "views/zoomlevelinfo.h"
#include <QGraphicsSceneHoverEvent>
#include <QGraphicsSceneMouseEvent>
#include <QPainter>
#include <QStandardPaths>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QTest>
#include <algorithm>

class DetailsHeaderTest : public QObject
{
    Q_OBJECT

    static KItemListHeaderWidget *header(KItemListView *list)
    {
        for (auto *item : list->scene()->items()) {
            if (auto *candidate = dynamic_cast<KItemListHeaderWidget *>(item)) {
                return candidate;
            }
        }
        return nullptr;
    }

    static QImage render(KItemListHeaderWidget *item)
    {
        QImage image(item->size().toSize(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        item->paint(&painter, nullptr);
        return image;
    }

    static QRectF roleRect(KItemListHeaderWidget *item, const QByteArray &role)
    {
        qreal width = item->leftPadding() + item->rightPadding();
        for (const auto &column : item->columns()) {
            width += item->columnWidth(column);
        }
        qreal x = item->leftPadding() - item->offset();
        if (item->layoutDirection() == Qt::RightToLeft) {
            x += qMax<qreal>(0, item->size().width() - width);
        }
        auto columns = item->columns(); // Public order is logical; painting order is physical.
        if (item->layoutDirection() == Qt::RightToLeft) {
            std::reverse(columns.begin(), columns.end());
        }
        for (const auto &column : columns) {
            const qreal columnWidth = item->columnWidth(column);
            if (column == role) {
                return QRectF(x, 0, columnWidth, item->size().height());
            }
            x += columnWidth;
        }
        return {};
    }

    static void mouse(KItemListHeaderWidget *item, QEvent::Type type, const QPointF &position, const QPointF &previous = {})
    {
        QGraphicsSceneMouseEvent event(type);
        event.setButton(type == QEvent::GraphicsSceneMouseMove ? Qt::NoButton : Qt::LeftButton);
        event.setButtons(type == QEvent::GraphicsSceneMouseRelease ? Qt::NoButton : Qt::LeftButton);
        event.setPos(position);
        event.setLastPos(previous);
        event.setScenePos(item->mapToScene(position));
        item->scene()->sendEvent(item, &event);
    }

    static void hover(KItemListHeaderWidget *item, const QPointF &position)
    {
        QGraphicsSceneHoverEvent event(QEvent::GraphicsSceneHoverMove);
        event.setPos(position);
        event.setScenePos(item->mapToScene(position));
        item->scene()->sendEvent(item, &event);
    }

    static QPair<int, int> connectorGaps(WinixExplorerView &view, qreal trunkSceneX, QImage *capture = nullptr, int firstPair = 0, int lastPair = -1)
    {
        auto *container = view.findChild<KItemListContainer *>();
        auto *graphics = container->findChild<QGraphicsView *>();
        auto *list = container->controller()->view();
        const auto pixmap = graphics->viewport()->grab();
        const QImage image = pixmap.toImage();
        if (capture) *capture = image;
        const qreal dpr = pixmap.devicePixelRatio();
        const auto transform = graphics->viewportTransform();
        const int trunkX = qRound(transform.map(QPointF(trunkSceneX, 0)).x() * dpr);
        const int radius = qCeil(2 * dpr);
        const int backgroundX = trunkX + qCeil(7 * dpr);
        const int headerBottom = qCeil(transform.map(list->mapToScene(QPointF(0, header(list)->size().height()))).y() * dpr);
        int samples = 0;
        int holes = 0;
        for (int i = firstPair; i + 1 < container->controller()->model()->count() && (lastPair < 0 || i <= lastPair); ++i) {
            const auto previous = list->mapRectToScene(list->itemRect(i));
            const auto next = list->mapRectToScene(list->itemRect(i + 1));
            const int start = qCeil(transform.map(QPointF(trunkSceneX, previous.bottom())).y() * dpr);
            const int end = qFloor(transform.map(QPointF(trunkSceneX, next.top())).y() * dpr) - 1;
            for (int y = qMax(start, headerBottom + 1); y <= qMin(end, image.height() - 1); ++y) {
                if (trunkX - radius < 0 || backgroundX >= image.width()) continue;
                const QColor background = image.pixelColor(backgroundX, y);
                bool painted = false;
                for (int x = trunkX - radius; x <= trunkX + radius; ++x) {
                    painted |= image.pixelColor(x, y) != background;
                }
                ++samples;
                holes += !painted;
            }
        }
        return {samples, holes};
    }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(!qEnvironmentVariableIsSet("WINIX_HEADER_TEST_PROFILE"));
        GeneralSettings::setGlobalViewProps(false);
        DetailsModeSettings::setExpandableFolders(true);
        GeneralSettings::self()->save();
        DetailsModeSettings::self()->save();
    }

    void sharedAppearance_data()
    {
        QTest::addColumn<bool>("dark");
        QTest::addColumn<bool>("rtl");
        QTest::addColumn<bool>("boxes");
        for (bool dark : {false, true}) {
            for (bool rtl : {false, true}) {
                for (bool boxes : {false, true}) {
                    QTest::newRow(qPrintable(QStringLiteral("dark-%1-rtl-%2-boxes-%3").arg(dark).arg(rtl).arg(boxes))) << dark << rtl << boxes;
                }
            }
        }
    }

    void sharedAppearance()
    {
        QFETCH(bool, dark);
        QFETCH(bool, rtl);
        QFETCH(bool, boxes);
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QFile file(directory.filePath(QStringLiteral("Sample.txt")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("header fixture");
        file.close();
        QApplication::setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        WinixExplorerView view(QUrl::fromLocalFile(directory.path()), nullptr);
        view.resize(900, 450);
        view.setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        view.show();
        view.readSettings();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QTRY_COMPARE(view.itemsCount(), 1);
        auto *container = view.findChild<KItemListContainer *>();
        QVERIFY(container);
        auto *list = container->controller()->view();
        QList<QImage> reference;
        qreal referenceHeight = 0;
        QFont referenceFont;
        QPalette referencePalette;
        // Switch through a hidden-header layout too: no stale height or interaction state.
        view.setViewMode(WinixExplorerView::IconsView);
        QVERIFY(!list->isHeaderVisible());
        for (const auto mode : {WinixExplorerView::ExplorerDetailsView, WinixExplorerView::DetailsView, WinixExplorerView::ExplorerDetailsView}) {
            view.setViewMode(mode);
            view.setVisibleRoles({"text", "size", "type"});
            auto *item = header(list);
            QVERIFY(item);
            QCOMPARE(item->layoutDirection(), rtl ? Qt::RightToLeft : Qt::LeftToRight);
            QCOMPARE(item->columns(), view.visibleRoles());
            QVERIFY(list->isHeaderVisible());
            auto *fileList = qobject_cast<WinixExplorerItemListView *>(list);
            QVERIFY(fileList);
            fileList->setItemCheckBoxesStyle();
            fileList->setEnabledSelectionToggles(boxes ? WinixExplorerItemListView::True : WinixExplorerItemListView::False);
            list->header()->setAutomaticColumnResizing(false);
            list->header()->setColumnWidths({{"text", 300}, {"size", 130}, {"type", 200}});
            QCOMPARE(list->header()->leftPadding(), qreal(ExplorerDetailsModeSettings::leftPadding()));
            QCOMPARE(list->header()->rightPadding(), qreal(ExplorerDetailsModeSettings::rightPadding()));
            if (!qEnvironmentVariableIsSet("WINIX_HEADER_NATIVE_PALETTE")) {
                auto colors = QApplication::palette();
                colors.setColor(QPalette::Base, dark ? QColor("#141414") : QColor("#ffffff"));
                colors.setColor(QPalette::Text, dark ? QColor("#eeeeee") : QColor("#232629"));
                colors.setColor(QPalette::AlternateBase, dark ? QColor("#323232") : QColor("#f3f3f3"));
                item->setPalette(colors);
            }
            QCoreApplication::processEvents();
            // Let native activation/hover animations settle before comparing complete pixels.
            QTest::qWait(220);
            QCOMPARE(roleRect(item, "text").left() > roleRect(item, "type").left(), rtl);
            QCOMPARE(item->selectionCheckBoxRect().isEmpty(), !boxes);
            QList<QImage> images;
            hover(item, QPointF(-10, -10));
            view.setSortRole("size");
            view.setSortOrder(Qt::AscendingOrder);
            images.append(render(item));
            view.setSortOrder(Qt::DescendingOrder);
            images.append(render(item));
            const auto center = roleRect(item, "size").center();
            hover(item, center);
            images.append(render(item));
            mouse(item, QEvent::GraphicsSceneMousePress, center);
            images.append(render(item));
            mouse(item, QEvent::GraphicsSceneMouseRelease, center);
            QCOMPARE(view.sortOrder(), Qt::AscendingOrder);
            QVERIFY(images.at(0) != images.at(1)); // Both sort directions remain visible.
            QVERIFY(images.at(1) != images.at(2)); // Hover still gives visible feedback.
            hover(item, QPointF(-10, -10));
            // A resize grip must still change the same metadata column in either layout.
            const auto grip = roleRect(item, "size").topRight() + QPointF(0, item->size().height() / 2);
            const qreal width = item->columnWidth("size");
            mouse(item, QEvent::GraphicsSceneMousePress, grip);
            mouse(item, QEvent::GraphicsSceneMouseMove, grip + QPointF(25, 0), grip);
            mouse(item, QEvent::GraphicsSceneMouseRelease, grip + QPointF(25, 0));
            QCOMPARE(item->columnWidth("size"), width + 25);
            if (boxes) {
                const auto check = item->selectionCheckBoxRect().center();
                for (int expected : {1, 0}) {
                    mouse(item, QEvent::GraphicsSceneMousePress, check);
                    mouse(item, QEvent::GraphicsSceneMouseRelease, check);
                    QCOMPARE(view.selectedItemsCount(), expected);
                }
            }
            const QString shots = qEnvironmentVariable("WINIX_HEADER_SHOTS");
            if (!shots.isEmpty()) {
                QVERIFY(QDir().mkpath(shots));
                const QString prefix = QStringLiteral("%1/%2-%3").arg(shots, QString::fromLatin1(QTest::currentDataTag()),
                    mode == WinixExplorerView::DetailsView ? QStringLiteral("tree") : QStringLiteral("details"));
                QVERIFY(images.first().save(prefix + QStringLiteral("-header.png")));
                QVERIFY(view.grab().save(prefix + QStringLiteral("-view.png")));
            }
            if (reference.isEmpty()) {
                reference = images;
                referenceHeight = item->size().height();
                referenceFont = item->font();
                referencePalette = item->palette();
            } else {
                QCOMPARE(item->size().height(), referenceHeight);
                QCOMPARE(item->font(), referenceFont);
                for (auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
                    for (auto role : {QPalette::Base, QPalette::Text, QPalette::Mid, QPalette::AlternateBase}) {
                        QCOMPARE(item->palette().color(group, role), referencePalette.color(group, role));
                    }
                }
                // Native desktop focus and Breeze animation states are external to the layout.
                // Compare full pixels on the controlled offscreen platform; native runs check
                // identical metrics/palette and actual input, and retain screenshots for review.
                if (QGuiApplication::platformName() == QLatin1String("offscreen")) {
                    QCOMPARE(images, reference);
                } else {
                    for (qsizetype i = 0; i < images.size(); ++i) QCOMPARE(images[i].size(), reference[i].size());
                }
            }
            // The side gutter is continuous with the header background in both directions.
            const QImage &plain = images.first();
            const int edge = rtl ? plain.width() - 2 : 1;
            QCOMPARE(plain.pixelColor(edge, plain.height() / 2), item->palette().color(QPalette::Base));
        }
    }

    void treeKeepsHierarchy_data()
    {
        QTest::addColumn<bool>("rtl");
        QTest::newRow("ltr") << false;
        QTest::newRow("rtl") << true;
    }

    void treeKeepsHierarchy()
    {
        QFETCH(bool, rtl);
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QVERIFY(QDir(directory.path()).mkdir(QStringLiteral("Folder")));
        QFile child(directory.filePath(QStringLiteral("Folder/Child.txt")));
        QVERIFY(child.open(QIODevice::WriteOnly));
        child.write("tree fixture");
        child.close();
        {
            ViewProperties props(QUrl::fromLocalFile(directory.path()));
            props.setViewMode(WinixExplorerView::DetailsView);
            props.setVisibleRoles({"text", "size", "type"});
            props.setHeaderColumnWidths({300, 130, 200});
        }
        QApplication::setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        WinixExplorerView view(QUrl::fromLocalFile(directory.path()), nullptr);
        view.resize(900, 450);
        view.setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        view.setViewMode(WinixExplorerView::DetailsView);
        view.setVisibleRoles({"text", "size", "type"});
        view.show();
        view.readSettings();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QTRY_COMPARE(view.itemsCount(), 1);
        auto *container = view.findChild<KItemListContainer *>();
        QVERIFY(container);
        auto *list = container->controller()->view();
        auto *model = qobject_cast<KFileItemModel *>(container->controller()->model());
        QVERIFY(model);
        QVERIFY(list->supportsItemExpanding());
        model->setExpanded(0, true);
        QTRY_COMPARE(model->count(), 2);
        QVERIFY(model->isExpanded(0));
        auto *item = header(list);
        QVERIFY(item);
        QCOMPARE(item->layoutDirection(), rtl ? Qt::RightToLeft : Qt::LeftToRight);
        list->header()->setAutomaticColumnResizing(false);
        list->header()->setColumnWidths({{"text", 300}, {"size", 130}, {"type", 200}});
        const auto original = list->visibleRoles();
        const auto start = roleRect(item, "text").center();
        const auto type = roleRect(item, "type");
        const auto end = QPointF(rtl ? type.left() + 8 : type.right() - 8, type.center().y());
        mouse(item, QEvent::GraphicsSceneMousePress, start);
        mouse(item, QEvent::GraphicsSceneMouseMove, end, start);
        mouse(item, QEvent::GraphicsSceneMouseRelease, end);
        QVERIFY(list->visibleRoles() != original);
        QCOMPARE(list->visibleRoles(), (QList<QByteArray>{"size", "type", "text"}));
        QCOMPARE(ViewProperties(QUrl::fromLocalFile(directory.path())).visibleRoles(), list->visibleRoles());
        QCOMPARE(ViewProperties(QUrl::fromLocalFile(directory.path())).headerColumnWidths(), (QList<int>{130, 200, 300}));
        QVERIFY(model->isExpanded(0));
        const QString shots = qEnvironmentVariable("WINIX_HEADER_SHOTS");
        if (!shots.isEmpty()) {
            QVERIFY(QDir().mkpath(shots));
            QVERIFY(view.grab().save(QStringLiteral("%1/expanded-tree-%2.png").arg(shots, QString::fromLatin1(QTest::currentDataTag()))));
        }
        model->setExpanded(0, false);
        QTRY_COMPARE(model->count(), 1);
        view.setViewMode(WinixExplorerView::ExplorerDetailsView);
        view.setViewMode(WinixExplorerView::DetailsView);
        QCOMPARE(view.visibleRoles(), (QList<QByteArray>{"size", "type", "text"}));
        QCOMPARE(list->header()->columnWidth("text"), 300);
    }

    void sharedRows_data()
    {
        QTest::addColumn<bool>("rtl");
        QTest::newRow("ltr") << false;
        QTest::newRow("rtl") << true;
    }

    void sharedRows()
    {
        QFETCH(bool, rtl);
        const bool treeExpansion = DetailsModeSettings::expandableFolders();
        const bool flatExpansion = ExplorerDetailsModeSettings::expandableFolders();
        const auto restore = qScopeGuard([=] {
            DetailsModeSettings::setExpandableFolders(treeExpansion);
            ExplorerDetailsModeSettings::setExpandableFolders(flatExpansion);
            DetailsModeSettings::self()->save();
            ExplorerDetailsModeSettings::self()->save();
        });
        DetailsModeSettings::setExpandableFolders(false);
        ExplorerDetailsModeSettings::setExpandableFolders(false);
        DetailsModeSettings::self()->save();
        ExplorerDetailsModeSettings::self()->save();
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QFile file(directory.filePath(QStringLiteral("Sample.txt")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("same row");
        file.close();
        QApplication::setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        WinixExplorerView view(QUrl::fromLocalFile(directory.path()), nullptr);
        view.resize(900, 450);
        view.show();
        view.readSettings();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QTRY_COMPARE(view.itemsCount(), 1);
        auto *list = view.findChild<KItemListContainer *>()->controller()->view();
        QList<QImage> reference;
        QList<QRectF> referenceGeometry;
        for (const auto mode : {WinixExplorerView::ExplorerDetailsView, WinixExplorerView::DetailsView}) {
            view.setViewMode(mode);
            view.setVisibleRoles({"type", "text", "size"});
            list->header()->setAutomaticColumnResizing(false);
            list->header()->setColumnWidths({{"type", 200}, {"text", 300}, {"size", 130}});
            KStandardItemListWidget *row = nullptr;
            for (auto *item : list->childItems()) {
                auto *candidate = dynamic_cast<KStandardItemListWidget *>(item);
                if (candidate && candidate->index() == 0 && candidate->isVisible()) row = candidate;
            }
            QVERIFY(row);
            QVERIFY(!row->supportsItemExpanding());
            QList<QImage> images;
            for (int state : {0, 1, 2}) {
                row->setSelected(state == 1);
                row->setHovered(state == 2);
                QTest::qWait(200);
                QImage image(row->size().toSize(), QImage::Format_ARGB32_Premultiplied);
                image.fill(list->styleOption().palette.color(QPalette::Base));
                QPainter painter(&image);
                row->paint(&painter, nullptr, &view);
                painter.end();
                images.append(image);
            }
            const QList<QRectF> geometry{row->rect(), row->iconRect(), row->textRect(), row->selectionRect()};
            if (reference.isEmpty()) {
                reference = images;
                referenceGeometry = geometry;
            } else {
                QCOMPARE(geometry, referenceGeometry);
                if (QGuiApplication::platformName() == QLatin1String("offscreen")) QCOMPARE(images, reference);
            }
            const QString shots = qEnvironmentVariable("WINIX_HEADER_SHOTS");
            if (!shots.isEmpty()) {
                QVERIFY(QDir().mkpath(shots));
                for (qsizetype i = 0; i < images.size(); ++i) {
                    QVERIFY(images[i].save(QStringLiteral("%1/row-%2-%3-%4.png").arg(shots, QString::fromLatin1(QTest::currentDataTag()))
                        .arg(int(mode)).arg(i)));
                }
            }
        }
    }

    void sharedDefaultsAndPadding()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto url = QUrl::fromLocalFile(directory.path());
        for (const auto mode : {WinixExplorerView::DetailsView, WinixExplorerView::ExplorerDetailsView}) {
            ViewProperties props(url);
            props.setViewMode(mode);
            QCOMPARE(props.visibleRoles(), (QList<QByteArray>{"text", "modificationtime", "type", "size"}));
        }
        QCOMPARE(DetailsModeSettings::previewSize(), ExplorerDetailsModeSettings::previewSize());
        // Existing customized Details margins must apply to Tree as well, without normalization in the test.
        ExplorerDetailsModeSettings::setLeftPadding(11);
        ExplorerDetailsModeSettings::setRightPadding(7);
        ExplorerDetailsModeSettings::self()->save();
        WinixExplorerView view(url, nullptr);
        view.resize(900, 450);
        view.show();
        view.readSettings();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        auto *list = view.findChild<KItemListContainer *>()->controller()->view();
        qreal rowHeight = 0;
        for (const auto mode : {WinixExplorerView::ExplorerDetailsView, WinixExplorerView::DetailsView}) {
            view.setViewMode(mode);
            QCOMPARE(list->header()->leftPadding(), 11);
            QCOMPARE(list->header()->rightPadding(), 7);
            QCOMPARE(list->styleOption().padding, 1);
            QCOMPARE(list->styleOption().verticalMargin, GeneralSettings::compactExplorerDetails() ? 4 : 10);
            if (rowHeight) {
                QCOMPARE(list->itemSize().height(), rowHeight);
            }
            rowHeight = list->itemSize().height();
        }
        list->header()->setSidePadding(17, 9);
        view.setViewMode(WinixExplorerView::ExplorerDetailsView);
        QCOMPARE(list->header()->leftPadding(), 17);
        QCOMPARE(list->header()->rightPadding(), 9);
        ExplorerDetailsModeSettings::setLeftPadding(13);
        ExplorerDetailsModeSettings::setRightPadding(10);
        ExplorerDetailsModeSettings::self()->save();
    }
    void treeConnectors_data()
    {
        QTest::addColumn<int>("iconSize");
        QTest::addColumn<bool>("rtl");
        QTest::addColumn<bool>("compact");
        QTest::addColumn<bool>("moved");
        for (int size : {16, 96, 128}) {
            for (bool rtl : {false, true}) {
                for (bool compact : {false, true}) {
                    for (bool moved : {false, true}) {
                        QTest::newRow(qPrintable(QStringLiteral("size-%1-rtl-%2-compact-%3-moved-%4").arg(size).arg(rtl).arg(compact).arg(moved)))
                            << size << rtl << compact << moved;
                    }
                }
            }
        }
    }

    void treeConnectors()
    {
        QFETCH(int, iconSize);
        QFETCH(bool, rtl);
        QFETCH(bool, compact);
        QFETCH(bool, moved);
        const bool oldCompact = GeneralSettings::compactExplorerDetails();
        const auto restore = qScopeGuard([=] {
            GeneralSettings::setCompactExplorerDetails(oldCompact);
            GeneralSettings::self()->save();
        });
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QVERIFY(QDir(directory.path()).mkpath(QStringLiteral("A/Child")));
        for (const auto &name : {QStringLiteral("A/Child/Leaf.txt"), QStringLiteral("B.txt"), QStringLiteral("C.txt")}) {
            QFile file(directory.filePath(name));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("connector fixture");
        }
        QApplication::setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        WinixExplorerView view(QUrl::fromLocalFile(directory.path()), nullptr);
        view.resize(1100, 800);
        view.setViewMode(WinixExplorerView::DetailsView);
        view.show();
        GeneralSettings::setCompactExplorerDetails(compact);
        GeneralSettings::self()->save();
        view.readSettings();
        view.setPreviewsShown(false);
        view.setZoomLevel(ZoomLevelInfo::zoomLevelForIconSize(QSize(iconSize, iconSize)));
        view.writeSettings();
        view.setVisibleRoles(moved ? QList<QByteArray>{"type", "text", "size"} : QList<QByteArray>{"text", "type", "size"});
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QTRY_COMPARE(view.itemsCount(), 3);
        auto *container = view.findChild<KItemListContainer *>();
        auto *list = container->controller()->view();
        auto *model = qobject_cast<KFileItemModel *>(container->controller()->model());
        QVERIFY(model);
        model->setExpanded(model->index(QUrl::fromLocalFile(directory.filePath(QStringLiteral("A")))), true);
        QTRY_COMPARE(model->count(), 4);
        model->setExpanded(model->index(QUrl::fromLocalFile(directory.filePath(QStringLiteral("A/Child")))), true);
        QTRY_COMPARE(model->count(), 5);
        list->header()->setAutomaticColumnResizing(false);
        list->header()->setColumnWidths({{"text", 760}, {"type", 160}, {"size", 100}});
        const auto trunkX = [&](int index = 0) {
            for (auto *item : list->childItems()) {
                if (auto *row = dynamic_cast<KStandardItemListWidget *>(item); row && row->index() == index && row->isVisible()) {
                    return row->mapToScene(row->expansionToggleRect().center()).x();
                }
            }
            return qreal(-1);
        };
        QTest::qWait(150);
        QVERIFY(trunkX() >= 0);
        QCOMPARE(list->styleOption().iconSize, iconSize);
        QCOMPARE(list->styleOption().verticalMargin, compact ? 4 : 10);
        QImage image;
        const auto initial = connectorGaps(view, trunkX(), &image);
        const QString shots = qEnvironmentVariable("WINIX_HEADER_SHOTS");
        if (!shots.isEmpty()) {
            QVERIFY(QDir().mkpath(shots));
            QVERIFY(image.save(QStringLiteral("%1/connectors-%2.png").arg(shots, QString::fromLatin1(QTest::currentDataTag()))));
        }
        QVERIFY(initial.first > 0);
        QVERIFY2(initial.second == 0, qPrintable(QStringLiteral("%1 of %2 gap scanlines have no tree trunk").arg(initial.second).arg(initial.first)));
        // The first child's stem also bridges the gap below its parent icon.
        const auto childStem = connectorGaps(view, trunkX(1), nullptr, 0, 0);
        QVERIFY(childStem.first > 0);
        QCOMPARE(childStem.second, 0);
        // Selection/hover overhangs must not erase the neighboring connector segment.
        view.selectAll();
        QTest::qWait(200);
        QCOMPARE(connectorGaps(view, trunkX()).second, 0);
        container->controller()->selectionManager()->clearSelection();
        KStandardItemListWidget *hoveredRow = nullptr;
        for (auto *item : list->childItems()) {
            if (auto *row = dynamic_cast<KStandardItemListWidget *>(item); row && row->index() == 1 && row->isVisible()) hoveredRow = row;
        }
        QVERIFY(hoveredRow);
        hoveredRow->setHovered(true);
        QTest::qWait(200);
        QCOMPARE(connectorGaps(view, trunkX()).second, 0);
        hoveredRow->setHovered(false);
        QTest::qWait(200);
        // Changing the spacing live must update the paint bounds as well as the row positions.
        GeneralSettings::setCompactExplorerDetails(!compact);
        GeneralSettings::self()->save();
        view.readSettings();
        QTest::qWait(150);
        QCOMPARE(model->count(), 5);
        QCOMPARE(list->styleOption().verticalMargin, compact ? 10 : 4);
        const auto changed = connectorGaps(view, trunkX());
        QVERIFY(changed.first > 0);
        QCOMPARE(changed.second, 0);
        // Keep the connector continuous while rows are recycled at the viewport edges.
        view.resize(1100, 350);
        QTest::qWait(150);
        const qreal currentTrunkX = trunkX();
        QVERIFY(currentTrunkX >= 0);
        auto *bar = container->verticalScrollBar();
        if (bar->maximum() > 0) {
            bar->setValue(bar->maximum() / 2);
            QTest::qWait(200);
            const auto scrolled = connectorGaps(view, currentTrunkX);
            QVERIFY(scrolled.first > 0);
            QCOMPARE(scrolled.second, 0);
        }
    }


    void treeDeepZoom_data()
    {
        QTest::addColumn<bool>("rtl");
        QTest::addColumn<bool>("compact");
        QTest::addColumn<bool>("moved");
        for (bool rtl : {false, true}) for (bool compact : {false, true}) for (bool moved : {false, true}) {
            QTest::newRow(qPrintable(QStringLiteral("rtl-%1-compact-%2-moved-%3").arg(rtl).arg(compact).arg(moved))) << rtl << compact << moved;
        }
    }

    void treeDeepZoom()
    {
        QFETCH(bool, rtl);
        QFETCH(bool, compact);
        QFETCH(bool, moved);
        const bool oldCompact = GeneralSettings::compactExplorerDetails();
        const auto oldDirection = QApplication::layoutDirection();
        const auto restore = qScopeGuard([=] {
            GeneralSettings::setCompactExplorerDetails(oldCompact);
            GeneralSettings::self()->save();
            QApplication::setLayoutDirection(oldDirection);
        });
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QStringList names = {"web", ".next", "static", "chunks", "app", "cv-maker", "messages", "jobs", "make-cv", "assets"};
        QString path;
        QStringList folders;
        for (const auto &name : names) {
            path += (path.isEmpty() ? "" : "/") + name;
            folders << path;
            QVERIFY(QDir(directory.path()).mkpath(path + "/zz-sibling"));
            QFile file(directory.filePath(path + "/layout-123456789.js"));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("deep tree zoom regression");
        }
        QVERIFY(QDir(directory.path()).mkpath("zz-root"));
        GeneralSettings::setCompactExplorerDetails(compact);
        GeneralSettings::self()->save();
        QApplication::setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        WinixExplorerView view(QUrl::fromLocalFile(directory.path()), nullptr);
        view.resize(1000, 650);
        view.setViewMode(WinixExplorerView::DetailsView);
        view.readSettings();
        view.setHiddenFilesShown(true);
        view.setPreviewsShown(false);
        // Start at a size that failed even without a wheel event.
        view.setZoomLevel(3);
        view.setVisibleRoles(moved ? QList<QByteArray>{"modificationtime", "text", "type", "size"}
                                  : QList<QByteArray>{"text", "modificationtime", "type", "size"});
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        auto *container = view.findChild<KItemListContainer *>();
        auto *list = container->controller()->view();
        auto *model = qobject_cast<KFileItemModel *>(container->controller()->model());
        QVERIFY(model);
        for (const auto &folder : folders) {
            const auto url = QUrl::fromLocalFile(directory.filePath(folder));
            QTRY_VERIFY(model->index(url) >= 0);
            QVERIFY(model->setExpanded(model->index(url), true));
        }
        QTRY_COMPARE(model->count(), 31);
        list->header()->setAutomaticColumnResizing(false);
        list->header()->setColumnWidths({{"text", 335}, {"modificationtime", 220}, {"type", 180}, {"size", 100}});
        auto *graphics = container->findChild<QGraphicsView *>();
        QVERIFY(graphics);
        QStringList errors;
        const int indent = list->style()->pixelMetric(QStyle::PM_TreeViewIndentation);
        int observations = 0;
        const auto inspect = [&](const QString &tag, bool capture = false) {
            list->scrollToItem(model->index(QUrl::fromLocalFile(directory.filePath(folders.last() + "/layout-123456789.js"))));
            QTest::qWait(240);
            graphics->viewport()->repaint();
            qreal origin = -1;
            for (auto *item : list->childItems()) {
                auto *row = dynamic_cast<KStandardItemListWidget *>(item);
                if (!row || !row->isVisible() || row->index() < 0) continue;
                const int depth = row->data().value("expandedParentsCount").toInt();
                const auto toggle = row->expansionToggleRect();
                const auto text = row->textRect();
                const auto icon = row->iconRect();
                qreal leading = rtl ? header(list)->rightPadding() : header(list)->leftPadding();
                for (const auto &role : list->visibleRoles()) {
                    if (role == "text") break;
                    leading += list->header()->columnWidth(role);
                }
                const qreal center = rtl ? row->size().width() - toggle.center().x() : toggle.center().x();
                const qreal rowOrigin = center - depth * indent;
                // Leaves have no toggle hit target; their connectors are checked in the pixels below.
                if (!toggle.isEmpty()) {
                    if (origin < 0) origin = rowOrigin;
                    if (qAbs(rowOrigin - origin) > 1) errors << tag + QStringLiteral(": ancestor rails shift at depth %1").arg(depth);
                    if (qAbs(rowOrigin - leading - indent / 2.0) > 1) errors << tag + QStringLiteral(": indentation changes at depth %1").arg(depth);
                }
                const int readableWidth = qMin(list->styleOption().fontMetrics.horizontalAdvance(row->data().value("text").toString()), list->styleOption().fontMetrics.averageCharWidth() * 6);
                if (text.width() < readableWidth) errors << tag + QStringLiteral(": unreadable Name at depth %1 (%2 px)").arg(depth).arg(text.width());
                if (text.intersects(icon)) errors << tag + ": icon overlaps name";
                const QRectF cell(rtl ? row->size().width() - leading - list->header()->columnWidth("text") : leading,
                                  0, list->header()->columnWidth("text"), row->size().height());
                if (!cell.adjusted(-1, -1, 1, 1).contains(icon) || !cell.adjusted(-1, -1, 1, 1).contains(text)) errors << tag + ": Name content escapes its column";
                const qreal rootX = rtl ? row->size().width() - leading - indent / 2.0 : leading + indent / 2.0;
                const auto gaps = connectorGaps(view, row->mapToScene(QPointF(rootX, 0)).x());
                if (gaps.first > 0 && gaps.second > 0) errors << tag + QStringLiteral(": %1 unpainted trunk scanlines").arg(gaps.second);
                ++observations;
            }
            const QString shots = qEnvironmentVariable("WINIX_HEADER_SHOTS");
            if (capture && !shots.isEmpty()) {
                QDir().mkpath(shots);
                view.grab().save(QStringLiteral("%1/deep-%2-%3.png").arg(shots, QString::fromLatin1(QTest::currentDataTag()), tag));
            }
        };
        inspect("initial-48", true);
        for (int level = 0; level <= 16; ++level) {
            view.setZoomLevel(level);
            inspect(QStringLiteral("static-%1").arg(level), level == 2 || level == 4 || level == 8 || level == 16);
        }
        // Exercise the actual Ctrl-wheel path in both directions, keeping the tree expanded.
        for (int direction : {-1, 1}) for (int step = 0; step < 16; ++step) {
            const int previous = view.zoomLevel();
            const QPoint position = graphics->viewport()->mapTo(&view, graphics->viewport()->rect().center());
            QTest::wheelEvent(view.windowHandle(), position, QPoint(0, direction * 120), {}, Qt::ControlModifier);
            QTRY_COMPARE(view.zoomLevel(), previous + direction);
            inspect(QStringLiteral("wheel-%1-%2").arg(direction).arg(step));
        }
        view.setZoomLevel(0);
        QTest::qWait(80);
        QCOMPARE(list->header()->columnWidth("text"), 335);
        // Narrower stored widths and horizontal scrolling still use the same hierarchy geometry.
        list->header()->setColumnWidth("text", 180);
        view.setZoomLevel(8);
        inspect("narrow-128", true);
        container->horizontalScrollBar()->setValue(container->horizontalScrollBar()->maximum() / 2);
        inspect("horizontal-scroll", true);
        view.resize(720, 420);
        inspect("resized", true);
        view.setItemCheckBoxesStyle();
        auto *concreteList = qobject_cast<WinixExplorerItemListView *>(list);
        QVERIFY(concreteList);
        concreteList->setEnabledSelectionToggles(WinixExplorerItemListView::True);
        inspect("checkboxes", true);
        concreteList->setEnabledSelectionToggles(WinixExplorerItemListView::False);
        view.setPreviewsShown(true);
        view.setZoomLevel(4);
        inspect("previews", true);
        view.setPreviewsShown(false);
        view.setZoomLevel(8);
        list->header()->setAutomaticColumnResizing(true);
        inspect("automatic-width", true);
        list->header()->setAutomaticColumnResizing(false);
        list->header()->setColumnWidth("text", 180);
        const qreal expandedWidth = list->header()->columnWidth("text");
        model->setExpanded(model->index(QUrl::fromLocalFile(directory.filePath(folders.at(3)))), false);
        QTRY_VERIFY(model->count() < 31);
        QVERIFY(list->header()->columnWidth("text") < expandedWidth);
        model->setExpanded(model->index(QUrl::fromLocalFile(directory.filePath(folders.at(3)))), true);
        QTRY_VERIFY(model->index(QUrl::fromLocalFile(directory.filePath(folders.at(4)))) >= 0);
        QVERIFY(observations > 100);
        errors.removeDuplicates();
        QVERIFY2(errors.isEmpty(), qPrintable(errors.mid(0, 30).join('\n')));
    }

    void treeBranchHover_data()
    {
        QTest::addColumn<bool>("dark");
        QTest::addColumn<bool>("rtl");
        QTest::addColumn<bool>("open");
        QTest::addColumn<int>("inputAlpha");
        for (bool dark : {false, true}) for (bool rtl : {false, true}) for (bool open : {false, true}) for (int alpha : {255, 153}) {
            QTest::newRow(qPrintable(QStringLiteral("dark-%1-rtl-%2-open-%3-alpha-%4").arg(dark).arg(rtl).arg(open).arg(alpha)))
                << dark << rtl << open << alpha;
        }
    }

    void treeBranchHover()
    {
        QFETCH(bool, dark);
        QFETCH(bool, rtl);
        QFETCH(bool, open);
        QFETCH(int, inputAlpha);
        const bool native = qEnvironmentVariableIsSet("WINIX_HEADER_NATIVE_PALETTE");
        if (native) {
            QVERIFY(WinixExplorer::ExplorerExperience::plugin());
            QTRY_COMPARE(WinixExplorer::Colors::dark(), dark);
        }
        const auto oldPalette = QApplication::palette();
        const auto oldMode = qApp->property("winix.colors.mode");
        const auto oldTokens = qApp->property("winix.colors.tokens");
        const auto oldDirection = QApplication::layoutDirection();
        const auto restore = qScopeGuard([=] {
            QApplication::setPalette(oldPalette);
            qApp->setProperty("winix.colors.mode", oldMode);
            qApp->setProperty("winix.colors.tokens", oldTokens);
            QApplication::setLayoutDirection(oldDirection);
        });
        if (!native) {
            auto palette = oldPalette;
            palette.setColor(QPalette::Highlight, QColor(110, 120, 130, inputAlpha));
            QApplication::setPalette(palette);
            qApp->setProperty("winix.colors.mode", dark ? QStringLiteral("Dark") : QStringLiteral("System"));
            QVariantMap tokens;
            tokens.insert(QStringLiteral("ribbon.accent"), QColor(33, 151, 247));
            qApp->setProperty("winix.colors.tokens", tokens);
        }
        QApplication::setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        KStandardItemListWidgetInformant informant;
        QWidget window;
        QGraphicsScene scene;
        QGraphicsView graphics(&scene, &window);
        window.resize(500, 160);
        graphics.resize(500, 160);
        auto *row = new KStandardItemListWidget(&informant, nullptr);
        scene.addItem(row);
        row->setIndex(0);
        row->setLayout(KStandardItemListWidget::DetailsLayout);
        row->setSupportsItemExpanding(true);
        row->setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        row->resize(450, 30);
        KItemListStyleOption style;
        style.font = QApplication::font();
        style.fontMetrics = QFontMetrics(style.font);
        style.palette = QApplication::palette();
        style.padding = 1;
        style.iconSize = 16;
        style.verticalMargin = 10;
        style.showTreeBranches = true;
        row->setStyleOption(style);
        row->setIconSize(16);
        row->setVisibleRoles({"text"});
        row->setColumnWidth("text", 420);
        row->setSidePadding(13, 10);
        row->setSiblingsInformation(QBitArray(1, true));
        // Compare only the branch primitive; theme folder artwork can overlap the crop.
        QPixmap transparentIcon(16, 16);
        transparentIcon.fill(Qt::transparent);
        row->setData({{"text", QStringLiteral("Folder")}, {"iconPixmap", transparentIcon},
                      {"isExpandable", true}, {"isExpanded", open}, {"expandedParentsCount", 0}});
        const auto toggle = row->expansionToggleRect();
        QVERIFY(!toggle.isEmpty());
        const QRect crop = toggle.adjusted(-1, -1, 1, 1).toAlignedRect();
        const auto render = [&](bool hover) {
            row->setExpansionAreaHovered(hover);
            QImage image(row->size().toSize(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            row->paint(&painter, nullptr, &window);
            painter.end();
            return image.copy(crop);
        };
        const auto reference = [&](QColor color) {
            QStyleOption option;
            option.rect = toggle.toRect();
            option.state = QStyle::State_Item | QStyle::State_Sibling | QStyle::State_Children;
            if (open) option.state |= QStyle::State_Open;
            option.palette.setColor(QPalette::Text, color);
            QImage image(row->size().toSize(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            row->style()->drawPrimitive(QStyle::PE_IndicatorBranch, &option, &painter);
            painter.end();
            return image.copy(crop);
        };
        QStyleOption nativeOption;
        const QColor ordinary = nativeOption.palette.color(QPalette::Text);
        const QColor originalHover = nativeOption.palette.color(QPalette::Highlight);
        QColor requestedHover = dark ? WinixExplorer::Colors::color("ribbon.accent", nativeOption.palette, QPalette::Highlight) : originalHover;
        requestedHover.setAlphaF(originalHover.alphaF());
        QCOMPARE(render(false), reference(ordinary));
        const QImage hovered = render(true);
        QCOMPARE(hovered, reference(requestedHover));
        const auto original = reference(originalHover);
        if (dark) QVERIFY(hovered != original);
        bool hasVisiblePixels = false;
        for (int y = 0; y < hovered.height(); ++y) for (int x = 0; x < hovered.width(); ++x) {
            QCOMPARE(qAlpha(hovered.pixel(x, y)), qAlpha(original.pixel(x, y)));
            hasVisiblePixels |= qAlpha(hovered.pixel(x, y)) > 0;
        }
        QVERIFY(hasVisiblePixels);
        QCOMPARE(render(false), reference(ordinary));
        if (!native) {
            // Live System/absent-provider fallback uses the original native colors.
            qApp->setProperty("winix.colors.mode", QStringLiteral("System"));
            QCOMPARE(render(true), original);
            qApp->setProperty("winix.colors.mode", QVariant());
            QCOMPARE(render(true), original);
            if (dark) {
                qApp->setProperty("winix.colors.mode", QStringLiteral("Dark"));
                QCOMPARE(render(true), hovered);
            }
        }
        const QString shots = qEnvironmentVariable("WINIX_HEADER_SHOTS");
        if (!shots.isEmpty()) {
            QVERIFY(QDir().mkpath(shots));
            QVERIFY(hovered.save(QStringLiteral("%1/hover-%2.png").arg(shots, QString::fromLatin1(QTest::currentDataTag()))));
        }
    }

};

QTEST_MAIN(DetailsHeaderTest)
#include "detailsheadertest.moc"
