// SPDX-License-Identifier: GPL-2.0-or-later

#include "winixexplorermainwindow.h"
#include "winixexplorer_detailsmodesettings.h"
#include "winixexplorer_explorerdetailsmodesettings.h"
#include "winixexplorer_generalsettings.h"
#include "winixexplorerplacesmodelsingleton.h"
#include "winixexplorerurlnavigator.h"
#include "winixexplorerviewcontainer.h"
#include "kitemviews/kitemlistcontainer.h"
#include "kitemviews/kitemlistcontroller.h"
#include "kitemviews/kitemlistgroupheader.h"
#include "kitemviews/kitemlistheader.h"
#include "kitemviews/kitemlistview.h"
#include "kitemviews/kitemlistwidget.h"
#include "kitemviews/kitemmodelbase.h"
#include "kitemviews/private/kitemlistheaderwidget.h"
#include "kitemviews/private/kitemlistroleeditor.h"
#include "kitemviews/private/kitemlistselectiontoggle.h"
#include "search/winixexplorersearchbox.h"
#include "views/thispclocation.h"
#include "views/viewproperties.h"
#include "views/zoomlevelinfo.h"

#include <KActionCollection>
#include <KConfig>
#include <KConfigGroup>
#include <KDesktopFile>
#include <KEditToolBar>
#include <KFilePlaceEditDialog>
#include <KLocalizedString>
#include <KPageWidgetItem>
#include <KPluginMetaData>
#include <KPropertiesDialog>
#include <KSharedConfig>
#include <KStringHandler>
#include <KToolBar>
#include <KUrlComboBox>
#include <KUrlNavigator>
#include <KXMLGUIFactory>
#include <Baloo/IndexerConfig>

#include <QAccessible>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QFileInfo>
#include <QFileDialog>
#include <QGraphicsView>
#include <QImage>
#include <QInputDialog>
#include <QProcess>
#include <QProcessEnvironment>
#include <QWidgetAction>
#include <QLineEdit>
#include <QLabel>
#include <QListView>
#include <QListWidget>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollBar>
#include <QScopeGuard>
#include <QSlider>
#include <QSignalSpy>
#include <QTabBar>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTextLayout>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QUrlQuery>

#include <algorithm>

using namespace Qt::StringLiterals;

class RibbonIntegrationTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void loadsWithOrWithoutPlugin();
    void navigationIconsAndHistory();
    void navigationFrames();
    void copyCurrentFolderPath();
    void searchFieldResize_data();
    void searchFieldResize();
    void addressEditorDiscardsDraftOnBlur_data();
    void addressEditorDiscardsDraftOnBlur();
    void addressEditorInTabsAndSplitView();
    void navigationPaneVisibility();
    void independentGrouping();
    void collapsedGrouping_data();
    void collapsedGrouping();
    void viewAndSearch();
    void searchVisualLayout_data();
    void searchVisualLayout();
    void compactDetailsDensity();
    void itemCheckBoxes_data();
    void itemCheckBoxes();
    void previewAndDetailsPanes();
    void detailsLayoutsKeepSeparateSettings();
    void tilesAndContentLayouts();
    void detailsNameColumnMoves_data();
    void detailsNameColumnMoves();
    void compactGeometryAndOverflow_data();
    void compactGeometryAndOverflow();
    void homeAndContext();
    void shareCommands();
    void shareAccessDialogs();
    void pasteShortcut();
    void openWithListsApplicationsInOneMenu();
    void configureToolbarsPersistsChanges();
    void contextualTabsCustomization();
    void customRibbonTabs();
    void customizationParentCanDisappear();
    void customTabManagement();
    void customTabCaptions();
    void customizationUpgradesOldLayouts_data();
    void customizationUpgradesOldLayouts();
    void fileNameExtensions();
    void computerCommands();
    void computerDialogs();
    void computerRouting();
    void computerCustomization();
};

void RibbonIntegrationTest::initTestCase()
{
    KLocalizedString::setApplicationDomain("winixexplorer");
    QCoreApplication::setApplicationName(u"winixexplorer"_s);
}

static QAction *action(WinixExplorerMainWindow &window, const QString &id)
{
    return window.actionCollection()->action(id);
}

static bool ribbonLoaded(const WinixExplorerMainWindow &window)
{
    return window.xmlFile() == u"ribbonui.rc";
}

static QListWidget *findListWith(QWidget &widget, const QString &text)
{
    for (auto *list : widget.findChildren<QListWidget *>()) {
        if (!list->findItems(text, Qt::MatchExactly).isEmpty()) {
            return list;
        }
    }
    return nullptr;
}

void RibbonIntegrationTest::loadsWithOrWithoutPlugin()
{
    WinixExplorerMainWindow window;
    window.openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
    const bool expect = qEnvironmentVariableIsSet("WINIXEXPLORER_TEST_RIBBON");
    QCOMPARE(ribbonLoaded(window), expect);
    QVERIFY(window.toolBar()->actions().contains(action(window, u"url_navigators"_s)));
    QVERIFY(window.activeViewContainer()->urlNavigator());
    const auto *list = window.activeViewContainer()->view()->findChild<KItemListContainer *>()->controller()->view();
    if (expect) {
        QVERIFY(list->styleOption().itemCheckBoxes == list->enabledSelectionToggles());
        QVERIFY(window.findChild<QTabBar *>(u"ribbonTabs"_s));
        QVERIFY(window.toolBar()->actions().contains(action(window, u"view_redisplay"_s)));
    } else {
        QVERIFY(!list->styleOption().itemCheckBoxes);
    }
}

void RibbonIntegrationTest::itemCheckBoxes_data()
{
    QTest::addColumn<Qt::LayoutDirection>("direction");
    QTest::newRow("left-to-right") << Qt::LeftToRight;
    QTest::newRow("right-to-left") << Qt::RightToLeft;
}

void RibbonIntegrationTest::itemCheckBoxes()
{
    QFETCH(Qt::LayoutDirection, direction);
    const auto originalDirection = QApplication::layoutDirection();
    const auto restoreDirection = qScopeGuard([originalDirection] { QApplication::setLayoutDirection(originalDirection); });
    QApplication::setLayoutDirection(direction);
    const bool rightToLeft = direction == Qt::RightToLeft;
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install the Ribbon plugin to exercise the item check boxes control.");
    }

    auto *settings = GeneralSettings::self();
    const bool originalSetting = settings->showSelectionToggle();
    const auto restore = qScopeGuard([settings, originalSetting] {
        settings->setShowSelectionToggle(originalSetting);
        settings->save();
    });
    settings->setShowSelectionToggle(false);
    QVERIFY(settings->save());

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    for (const auto &name : {u"alpha.txt"_s, u"beta.txt"_s}) {
        QFile file(directory.filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
    }
    const auto url = QUrl::fromLocalFile(directory.path());
    window.openDirectories({url}, false);
    window.resize(1260, 650);
    window.show();

    auto *view = window.activeViewContainer()->view();
    view->setViewMode(WinixExplorerView::IconsView);
    auto *container = view->findChild<KItemListContainer *>();
    auto *list = container->controller()->view();
    QTRY_COMPARE(view->itemsCount(), 2);
    auto *checkBoxes = window.findChild<QCheckBox *>(u"ribbon_selection_markers"_s);
    QVERIFY(checkBoxes && checkBoxes->isVisible() && checkBoxes->isEnabled());
    QVERIFY(!checkBoxes->isChecked());
    QVERIFY(!list->enabledSelectionToggles());

    WinixExplorerMainWindow secondWindow;
    secondWindow.openDirectories({url}, false);
    auto *secondView = secondWindow.activeViewContainer()->view();
    auto *secondList = secondView->findChild<KItemListContainer *>()->controller()->view();
    auto *secondAction = action(secondWindow, u"ribbon_selection_markers"_s);
    QVERIFY(secondAction && !secondAction->isChecked());
    QVERIFY(!secondList->enabledSelectionToggles());

    auto *graphics = static_cast<QGraphicsView *>(container->viewport());
    const auto click = [graphics](QGraphicsWidget *item, const QRectF &box) {
        QTest::mouseClick(graphics->viewport(), Qt::LeftButton, Qt::NoModifier, graphics->mapFromScene(item->mapToScene(box.center())));
    };
    const auto paintPixel = [graphics](QGraphicsWidget *item, const QRectF &box) {
        QImage image(item->size().toSize(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        item->paint(&painter, nullptr, graphics->viewport());
        return image.pixelColor((box.topLeft() + QPointF(2, 2)).toPoint());
    };
    const QColor blue(0, 153, 255);
    const auto modes = {WinixExplorerView::IconsView, WinixExplorerView::CompactView, WinixExplorerView::TilesView, WinixExplorerView::ContentView,
                        WinixExplorerView::ExplorerDetailsView, WinixExplorerView::DetailsView};
    for (const auto mode : modes) {
        view->clearSelection();
        view->setViewMode(mode);
        checkBoxes->click();
        QVERIFY(checkBoxes->isChecked());
        QVERIFY(list->enabledSelectionToggles());
        QVERIFY(list->styleOption().itemCheckBoxes);
        QVERIFY(secondAction->isChecked());
        QVERIFY(secondList->styleOption().itemCheckBoxes);

        QList<KItemListWidget *> rows;
        KItemListHeaderWidget *header = nullptr;
        for (auto *item : list->childItems()) {
            if (auto *row = dynamic_cast<KItemListWidget *>(item); row && row->index() >= 0) {
                rows.append(row);
            }
            if (auto *candidate = dynamic_cast<KItemListHeaderWidget *>(item)) {
                header = candidate;
            }
        }
        QCOMPARE(rows.size(), 2);
        QVERIFY(header);
        auto *first = rows.first();
        first->setHovered(false);
        const QRectF firstBox = first->selectionToggleRect();
        QCOMPARE(firstBox.size(), QSizeF(KItemListSelectionToggle::checkBoxSize, KItemListSelectionToggle::checkBoxSize));
        if (mode == WinixExplorerView::IconsView) {
            QVERIFY(firstBox.top() <= first->iconRect().top());
            QCOMPARE(firstBox.center().x() > first->iconRect().center().x(), rightToLeft);
        } else {
            QVERIFY(rightToLeft ? firstBox.left() >= first->iconRect().right() : firstBox.right() <= first->iconRect().left());
        }

        const auto unhovered = paintPixel(first, firstBox);
        first->setHovered(true);
        QVERIFY(paintPixel(first, firstBox) != unhovered);
        for (auto *row : rows) {
            click(row, row->selectionToggleRect());
            row->setHovered(false);
            QVERIFY(row->isSelected());
            QCOMPARE(paintPixel(row, row->selectionToggleRect()), blue);
        }
        QCOMPARE(view->selectedItemsCount(), 2);

        const QRectF headerBox = header->selectionCheckBoxRect();
        QCOMPARE(headerBox.isEmpty(), mode != WinixExplorerView::ExplorerDetailsView);
        if (!headerBox.isEmpty()) {
            const auto sortOrder = view->sortOrder();
            QCOMPARE(paintPixel(header, headerBox), blue);
            click(header, headerBox);
            QCOMPARE(view->selectedItemsCount(), 0);
            QVERIFY(paintPixel(header, headerBox) != blue);
            click(header, headerBox);
            QCOMPARE(view->selectedItemsCount(), 2);
            QCOMPARE(view->sortOrder(), sortOrder);
        }

        checkBoxes->click();
        QVERIFY(!checkBoxes->isChecked());
        QVERIFY(!list->enabledSelectionToggles());
        QVERIFY(!list->styleOption().itemCheckBoxes);
        QVERIFY(!secondAction->isChecked());
        QVERIFY(!secondList->styleOption().itemCheckBoxes);
        QVERIFY(header->selectionCheckBoxRect().isEmpty());
        QVERIFY(paintPixel(first, firstBox) != blue);
        QCOMPARE(view->selectedItemsCount(), 2);
    }
    const KConfig savedSettings(u"winixexplorerrc"_s, KConfig::SimpleConfig);
    QVERIFY(!savedSettings.group("General").readEntry("ShowSelectionToggle", true));

    secondView->setSelectionModeEnabled(true);
    checkBoxes->click();
    QVERIFY(list->enabledSelectionToggles());
    QVERIFY(!secondList->enabledSelectionToggles());
    QVERIFY(!secondList->styleOption().itemCheckBoxes);
    secondView->setSelectionModeEnabled(false);
    QVERIFY(secondList->enabledSelectionToggles());
    QVERIFY(secondList->styleOption().itemCheckBoxes);
}

void RibbonIntegrationTest::fileNameExtensions()
{
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install the Ribbon plugin to exercise the file name extensions control.");
    }
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QList<QString> names{u"virus.txt.exe"_s, u"archive.tar.gz"_s, u".bashrc"_s, u"README"_s, u"folder.name"_s};
    for (const auto &name : names.sliced(0, 4)) {
        QFile file(directory.filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
    }
    QVERIFY(QDir(directory.path()).mkdir(u"folder.name"_s));
    const auto url = QUrl::fromLocalFile(directory.path());
    window.openDirectories({url}, false);
    window.resize(1260, 650);
    window.show();

    auto *view = window.activeViewContainer()->view();
    auto *list = view->findChild<KItemListContainer *>()->controller()->view();
    view->setHiddenFilesShown(true);
    QTRY_COMPARE(view->itemsCount(), 5);

    auto *extensions = window.findChild<QCheckBox *>(u"ribbon_extensions"_s);
    QVERIFY(extensions && extensions->isVisible() && extensions->isEnabled());
    QVERIFY(extensions->isChecked());
    auto *extensionAction = action(window, u"ribbon_extensions"_s);
    QVERIFY(extensionAction);
    const auto restore = qScopeGuard([extensionAction] {
        if (!extensionAction->isChecked()) {
            extensionAction->trigger();
        }
    });

    WinixExplorerMainWindow secondWindow;
    secondWindow.openDirectories({url}, false);
    auto *secondList = secondWindow.activeViewContainer()->view()->findChild<KItemListContainer *>()->controller()->view();
    auto *secondAction = action(secondWindow, u"ribbon_extensions"_s);
    QVERIFY(secondAction && secondAction->isChecked());

    const auto visibleRow = [list](const QString &name) -> KItemListWidget * {
        for (auto *child : list->childItems()) {
            if (auto *row = dynamic_cast<KItemListWidget *>(child); row && row->data().value("text").toString() == name) {
                return row;
            }
        }
        return nullptr;
    };
    const auto modes = {WinixExplorerView::IconsView, WinixExplorerView::CompactView, WinixExplorerView::DetailsView, WinixExplorerView::ExplorerDetailsView};
    view->selectItems(QRegularExpression(u"^virus\\.txt\\.exe$"_s), true);
    QCOMPARE(view->selectedItemsCount(), 1);
    const auto mimeType = view->selectedItems().constFirst().mimetype();

    for (const auto mode : modes) {
        view->setViewMode(mode);
        view->setVisibleRoles({"text"});
        QList<qreal> fullWidths;
        for (const auto &name : names) {
            QTRY_VERIFY(visibleRow(name));
            fullWidths.append(visibleRow(name)->textRect().width());
        }

        extensions->click();
        QVERIFY(!extensions->isChecked());
        QVERIFY(!secondAction->isChecked());
        QVERIFY(!secondList->styleOption().showFileNameExtensions);

        const auto textWidth = [list, mode](const QString &text) -> qreal {
            const auto &style = list->styleOption();
            if (mode != WinixExplorerView::IconsView) {
                return style.fontMetrics.horizontalAdvance(text);
            }
            QTextLayout layout(KStringHandler::preProcessWrap(text), style.font);
            QTextOption option;
            option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
            layout.setTextOption(option);
            layout.beginLayout();
            QTextLine line = layout.createLine();
            line.setLineWidth(1000);
            const qreal width = line.naturalTextWidth();
            layout.endLayout();
            return width;
        };
        const qreal exeWidth = textWidth(names[0]) - textWidth(u"virus.txt"_s);
        const qreal archiveWidth = textWidth(names[1]) - textWidth(u"archive"_s);
        QCOMPARE(visibleRow(names[0])->textRect().width(), fullWidths[0] - exeWidth);
        QCOMPARE(visibleRow(names[1])->textRect().width(), fullWidths[1] - archiveWidth);
        for (qsizetype i = 2; i < names.size(); ++i) {
            QCOMPARE(visibleRow(names[i])->textRect().width(), fullWidths[i]);
        }
        QCOMPARE(view->selectedItemsCount(), 1);
        QCOMPARE(view->selectedItems().constFirst().url(), QUrl::fromLocalFile(directory.filePath(names[0])));
        QCOMPARE(view->selectedItems().constFirst().mimetype(), mimeType);
        QVERIFY(QFile::exists(directory.filePath(names[0])));

        extensions->click();
        QVERIFY(secondAction->isChecked());
        QCOMPARE(visibleRow(names[0])->textRect().width(), fullWidths[0]);
    }

    extensions->click();
    const KConfig savedSettings(u"winixexplorerrc"_s, KConfig::SimpleConfig);
    QVERIFY(!savedSettings.group("General").readEntry("ShowFileNameExtensions", true));
    view->renameSelectedItems();
    auto *graphics = static_cast<QGraphicsView *>(view->findChild<KItemListContainer *>()->viewport());
    KItemListRoleEditor *editor = nullptr;
    QTRY_VERIFY((editor = graphics->findChild<KItemListRoleEditor *>()));
    QCOMPARE(editor->toPlainText(), names[0]);
    QTest::keyClick(editor, Qt::Key_Escape);
}

void RibbonIntegrationTest::navigationIconsAndHistory()
{
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install the Ribbon plugin to exercise navigation styling.");
    }
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QVERIFY(QDir(directory.path()).mkdir(u"child"_s));
    const auto parent = QUrl::fromLocalFile(directory.path());
    const auto child = QUrl::fromLocalFile(directory.filePath(u"child"_s));
    window.openDirectories({child}, false);
    window.resize(1260, 650);
    window.show();

    auto *toolbar = window.toolBar();
    auto *back = qobject_cast<QToolButton *>(toolbar->widgetForAction(action(window, u"go_back"_s)));
    auto *forward = qobject_cast<QToolButton *>(toolbar->widgetForAction(action(window, u"go_forward"_s)));
    auto *up = qobject_cast<QToolButton *>(toolbar->widgetForAction(action(window, u"go_up"_s)));
    auto *refresh = qobject_cast<QToolButton *>(toolbar->widgetForAction(action(window, u"view_redisplay"_s)));
    auto *recent = qobject_cast<QToolButton *>(toolbar->widgetForAction(action(window, u"ribbon_address_history"_s)));
    QVERIFY(back && forward && up && refresh && recent);
    for (auto *button : {back, forward, up, refresh, recent}) {
        QTRY_COMPARE(button->iconSize(), QSize(16, 16));
        QTRY_VERIFY_WITH_TIMEOUT(!button->icon().isNull(), 1000);
    }
    QVERIFY(refresh->property("ribbonLocationControl").toBool());
    QCOMPARE(recent->popupMode(), QToolButton::InstantPopup);

    const auto backIcon = back->icon().pixmap(QSize(16, 16)).toImage();
    const auto forwardIcon = forward->icon().pixmap(QSize(16, 16)).toImage();
    up->click();
    QTRY_VERIFY(window.activeViewContainer()->url().matches(parent, QUrl::StripTrailingSlash));
    QVERIFY(back->isEnabled());
    QVERIFY(recent->isEnabled());
    QCOMPARE(back->icon().pixmap(QSize(16, 16)).toImage(), backIcon);
    back->click();
    QTRY_VERIFY(window.activeViewContainer()->url().matches(child, QUrl::StripTrailingSlash));
    QVERIFY(forward->isEnabled());
    QCOMPARE(forward->icon().pixmap(QSize(16, 16)).toImage(), forwardIcon);

    auto *menu = action(window, u"ribbon_history"_s)->menu();
    QVERIFY(menu);
    QCOMPARE(action(window, u"ribbon_address_history"_s)->menu(), menu);
    QTimer::singleShot(0, menu, &QMenu::close);
    recent->showMenu();
    QVERIFY(menu->actions().size() >= 2);
    menu->actions().constFirst()->trigger();
    QTRY_VERIFY(window.activeViewContainer()->url().matches(parent, QUrl::StripTrailingSlash));
}

void RibbonIntegrationTest::copyCurrentFolderPath()
{
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install the Ribbon plugin to exercise the address bar copy button.");
    }
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString folderName = u"مجلد #100%"_s;
    QVERIFY(QDir(directory.path()).mkdir(folderName));
    const QString folderPath = directory.filePath(folderName);
    QFile file(QDir(folderPath).filePath(u"selected.txt"_s));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();
    const auto folder = QUrl::fromLocalFile(folderPath);
    const auto parent = QUrl::fromLocalFile(directory.path());
    window.openDirectories({folder}, false);
    window.resize(1260, 650);
    window.show();
    QVERIFY(QTest::qWaitForWindowActive(&window));

    auto *toolbar = window.toolBar();
    auto *copyAction = action(window, u"ribbon_copy_folder_path"_s);
    QVERIFY(copyAction);
    const auto actions = toolbar->actions();
    const auto index = actions.indexOf(copyAction);
    QVERIFY(index > 0);
    QCOMPARE(actions.at(index - 1), action(window, u"view_redisplay"_s));
    QCOMPARE(actions.value(index + 1), action(window, u"ribbon_search_box"_s));
    auto *button = qobject_cast<QToolButton *>(toolbar->widgetForAction(copyAction));
    QVERIFY(button && button->isVisible());
    QVERIFY(button->property("ribbonLocationControl").toBool());
    QVERIFY(!button->icon().isNull());
    QCOMPARE(button->iconSize(), QSize(16, 16));
    window.findChild<QTabBar *>(u"ribbonTabs"_s)->setCurrentIndex(1);
    auto *homeCopy = window.findChild<QToolButton *>(u"edit_copy"_s);
    QVERIFY(homeCopy);
    QCOMPARE(button->icon().pixmap(QSize(16, 16)).toImage(), homeCopy->icon().pixmap(QSize(16, 16)).toImage());

    auto *first = window.activeViewContainer();
    QTRY_VERIFY(!action(window, u"stop"_s)->isEnabled());
    QTRY_VERIFY(action(window, u"edit_select_all"_s)->isEnabled());
    action(window, u"edit_select_all"_s)->trigger();
    QTRY_COMPARE(first->view()->selectedItemsCount(), 1);
    auto *clipboard = QApplication::clipboard();
    QTest::mouseClick(button, Qt::LeftButton);
    QCOMPARE(clipboard->text(), folderPath);
    QCOMPARE(first->view()->selectedItemsCount(), 1);

    action(window, u"replace_location"_s)->trigger();
    auto *editor = first->urlNavigator()->lineEdit();
    QTRY_VERIFY(editor->hasFocus());
    editor->setText(directory.path());
    clipboard->clear();
    QTest::mouseClick(button, Qt::LeftButton);
    QCOMPARE(clipboard->text(), folderPath);
    QCOMPARE(first->url(), folder);

    window.openNewTabAndActivate(parent);
    QTRY_COMPARE(window.activeViewContainer()->url(), parent);
    QTest::mouseClick(button, Qt::LeftButton);
    QCOMPARE(clipboard->text(), directory.path());

    auto *other = window.activeViewContainer();
    action(window, u"split_view_menu"_s)->trigger();
    QVERIFY(window.activeViewContainer() != other);
    window.changeUrl(folder);
    QTest::mouseClick(button, Qt::LeftButton);
    QCOMPARE(clipboard->text(), folderPath);
    other->view()->setFocus();
    QTRY_COMPARE(window.activeViewContainer(), other);
    QTest::mouseClick(button, Qt::LeftButton);
    QCOMPARE(clipboard->text(), directory.path());
}

void RibbonIntegrationTest::navigationFrames()
{
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install the Ribbon plugin to exercise the navigation frames.");
    }
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    window.openDirectories({QUrl::fromLocalFile(directory.path())}, false);
    window.resize(1260, 650);
    window.show();
    QVERIFY(QTest::qWaitForWindowActive(&window));

    auto *toolbar = window.toolBar();
    auto *address = toolbar->findChild<QWidget *>(u"ribbonLocationBar"_s);
    const auto *copy = toolbar->widgetForAction(action(window, u"ribbon_copy_folder_path"_s));
    auto *search = toolbar->findChild<QLineEdit *>(u"ribbonSearchBox"_s);
    QVERIFY(address && address->isVisible() && copy && copy->isVisible() && search && search->isVisible());

    // Exercise a fractional backing store even when the test display is at 100%.
    const bool dark = window.palette().window().color().lightness() < 128;
    const QColor accent = dark ? QColor(25, 167, 255) : QColor(0, 120, 212);
    const QColor normal = dark ? QColor(81, 81, 81) : QColor(180, 180, 180);
    const auto hasUniformFrame = [toolbar, accent, dark](const QRect &bounds, const QColor &expected) {
        constexpr qreal scale = 1.25;
        QImage image(toolbar->size() * scale, QImage::Format_RGB32);
        image.setDevicePixelRatio(scale);
        toolbar->render(&image);
        const int left = qRound(bounds.x() * scale);
        const int top = qRound(bounds.y() * scale);
        const int right = qRound((bounds.x() + bounds.width()) * scale) - 1;
        const int bottom = qRound((bounds.y() + bounds.height()) * scale) - 1;
        const auto strokeContrast = [&](QPoint pixel) {
            const QColor color = image.pixelColor(pixel);
            if (expected == accent) {
                return color.blue() - color.red();
            }
            return dark ? color.red() - 32 : 251 - color.red();
        };
        const auto hasSinglePixel = [&](QPoint pixel, QPoint normal) {
            return image.pixelColor(pixel) == expected && strokeContrast(pixel + normal) <= 8 && strokeContrast(pixel - normal) <= 8;
        };
        constexpr int corner = 6;
        for (int x = left + corner; x <= right - corner; ++x) {
            if (!hasSinglePixel(QPoint(x, top), QPoint(0, 1)) || !hasSinglePixel(QPoint(x, bottom), QPoint(0, 1))) {
                return false;
            }
        }
        for (int y = top + corner; y <= bottom - corner; ++y) {
            if (!hasSinglePixel(QPoint(left, y), QPoint(1, 0)) || !hasSinglePixel(QPoint(right, y), QPoint(1, 0))) {
                return false;
            }
        }
        // Allow for rasterizer rounding when comparing the mirrored antialiased curves.
        for (int y = 0; y < corner; ++y) {
            for (int x = 0; x < corner; ++x) {
                const int reference = strokeContrast(QPoint(left + x, top + y));
                for (QPoint point : {QPoint(right - x, top + y), QPoint(left + x, bottom - y), QPoint(right - x, bottom - y)}) {
                    if (qAbs(strokeContrast(point) - reference) > 12) {
                        return false;
                    }
                }
            }
        }
        return true;
    };

    const auto addressBounds = [&] { return address->geometry().united(copy->geometry()); };
    const auto searchBounds = [&] { return QRect(search->mapTo(toolbar, QPoint()), search->size()); };
    QTRY_VERIFY(hasUniformFrame(addressBounds(), normal));
    QTRY_VERIFY(hasUniformFrame(searchBounds(), normal));
    action(window, u"replace_location"_s)->trigger();
    QTRY_VERIFY(window.activeViewContainer()->urlNavigator()->lineEdit()->hasFocus());
    QTRY_VERIFY(hasUniformFrame(addressBounds(), accent));
    QVERIFY(hasUniformFrame(searchBounds(), normal));
    QTest::mouseClick(window.windowHandle(), Qt::LeftButton, Qt::NoModifier, search->mapTo(&window, search->rect().center()));
    QTRY_VERIFY(search->hasFocus());
    QTRY_VERIFY(hasUniformFrame(addressBounds(), normal));
    QVERIFY(hasUniformFrame(searchBounds(), accent));
    window.resize(1263, 650);
    QTRY_VERIFY(hasUniformFrame(addressBounds(), normal));
    QVERIFY(hasUniformFrame(searchBounds(), accent));
}

void RibbonIntegrationTest::addressEditorDiscardsDraftOnBlur_data()
{
    QTest::addColumn<bool>("thisPc");
    QTest::newRow("folder") << false;
    QTest::newRow("this-pc") << true;
}

void RibbonIntegrationTest::addressEditorDiscardsDraftOnBlur()
{
    QFETCH(bool, thisPc);
    if (thisPc && !ThisPc::plugin()) {
        QSKIP("Install the This PC plugin to exercise its address editor.");
    }

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QVERIFY(QDir(directory.path()).mkdir(u"child"_s));
    const auto start = thisPc ? ThisPc::url() : QUrl::fromLocalFile(directory.path());
    const QString draft = directory.filePath(u"child"_s);
    WinixExplorerMainWindow window;
    window.openDirectories({start}, false);
    window.resize(1260, 650);
    window.show();
    QVERIFY(QTest::qWaitForWindowActive(&window));

    auto *container = window.activeViewContainer();
    auto *navigator = container->urlNavigator();
    auto *editor = navigator->lineEdit();
    auto *address = window.findChild<QWidget *>(u"ribbonLocationBar"_s);
    const auto borderColor = [](QWidget *field) {
        auto *toolbar = field->window()->findChild<QToolBar *>(u"mainToolBar"_s, Qt::FindDirectChildrenOnly);
        const QPoint top = field->mapTo(toolbar, QPoint(field->width() / 2, 0));
        return toolbar->grab(QRect(top, QSize(1, 1))).toImage().pixelColor(0, 0);
    };
    const QColor idleBorder = address ? borderColor(address) : QColor();
    if (thisPc) {
        QVERIFY(!navigator->childAt(navigator->rect().center()));
    }
    const auto openEditor = [&] {
        if (thisPc) {
            const QPoint emptySpace = navigator->rect().center();
            QTest::mouseClick(window.windowHandle(), Qt::LeftButton, Qt::NoModifier, navigator->mapTo(&window, emptySpace));
        } else {
            action(window, u"replace_location"_s)->trigger();
        }
    };
    openEditor();
    QTRY_VERIFY(navigator->isUrlEditable() && editor->hasFocus());
    QCOMPARE(editor->selectedText(), editor->text());
    QColor focusedBorder;
    if (ribbonLoaded(window)) {
        QVERIFY(address);
        QTRY_VERIFY(borderColor(address) != idleBorder);
        focusedBorder = borderColor(address);
        QVERIFY(!editor->isClearButtonEnabled());
        QTRY_VERIFY(qAbs(editor->mapTo(address, editor->rect().center()).y() - address->rect().center().y()) <= 1);
        if (thisPc) {
            auto *fileEditor = navigator->fileNavigator()->editor()->lineEdit();
            fileEditor->ensurePolished();
            QCOMPARE(editor->font(), fileEditor->font());
            const auto *combo = qobject_cast<QComboBox *>(editor->parentWidget());
            QVERIFY(combo);
            const auto icon = combo->itemIcon(combo->currentIndex());
            QVERIFY(!icon.isNull());
            QCOMPARE(icon.pixmap(combo->iconSize()).toImage(), QIcon(u":/winixexplorer/sidebar/computer.svg"_s).pixmap(combo->iconSize()).toImage());
        }
    }
    const QString original = editor->text();
    editor->setText(draft);

    std::unique_ptr<QMenu> contextMenu(editor->createStandardContextMenu());
    contextMenu->popup(editor->mapToGlobal(editor->rect().bottomLeft()));
    QCoreApplication::processEvents();
    QVERIFY(navigator->isUrlEditable());
    QCOMPARE(editor->text(), draft);
    contextMenu->close();
    QTRY_VERIFY(editor->hasFocus());

    if (thisPc) {
        auto *dashboard = container->findChild<QWidget *>(u"thisPcView"_s);
        QVERIFY(dashboard && dashboard->isVisible());
        editor->selectAll();
        const QPoint content(dashboard->width() / 2, dashboard->height() - 20);
        QTest::mouseClick(window.windowHandle(), Qt::LeftButton, Qt::NoModifier, dashboard->mapTo(&window, content));
        QTRY_VERIFY(!navigator->isUrlEditable());
        QVERIFY(!editor->hasSelectedText());
        if (address) {
            QTRY_COMPARE(borderColor(address), idleBorder);
        }
        QCOMPARE(container->url(), start);

        openEditor();
        QTRY_VERIFY(navigator->isUrlEditable() && editor->hasFocus());
        QCOMPARE(editor->selectedText(), ThisPc::url().toString());
        editor->setText(draft);
    } else if (ribbonLoaded(window)) {
        auto *target = window.findChild<QWidget *>(u"ribbonSearchBox"_s);
        QVERIFY(target && target->isVisible() && target->isEnabled());
        QTest::mouseClick(window.windowHandle(), Qt::LeftButton, Qt::NoModifier, target->mapTo(&window, target->rect().center()));
        QTRY_VERIFY(target->hasFocus());
        QTRY_VERIFY(!navigator->isUrlEditable());
        QVERIFY(target->hasFocus());
        QTRY_COMPARE(borderColor(address), idleBorder);
        QTRY_COMPARE(borderColor(target), focusedBorder);
        QCOMPARE(container->url(), start);

        openEditor();
        QTRY_VERIFY(editor->hasFocus());
        QCOMPARE(editor->text(), original);
        editor->setText(draft);
    } else {
        container->view()->setFocus();
        QCoreApplication::processEvents();
        QVERIFY(navigator->isUrlEditable());
        QCOMPARE(editor->text(), draft);
        editor->setFocus();
    }

    QTest::keyClick(editor, Qt::Key_Return);
    QTRY_VERIFY(container->url().matches(QUrl::fromLocalFile(draft), QUrl::StripTrailingSlash));
}

void RibbonIntegrationTest::addressEditorInTabsAndSplitView()
{
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install the Ribbon plugin to exercise temporary address editing.");
    }

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QVERIFY(QDir(directory.path()).mkdir(u"child"_s));
    const auto parent = QUrl::fromLocalFile(directory.path());
    const auto child = QUrl::fromLocalFile(directory.filePath(u"child"_s));
    window.openDirectories({parent}, false);
    window.openNewTabAndActivate(child);
    window.resize(1260, 650);
    window.show();
    QVERIFY(QTest::qWaitForWindowActive(&window));

    action(window, u"activate_tab_0"_s)->trigger();
    auto *first = window.activeViewContainer();
    auto *navigator = first->urlNavigator();
    action(window, u"replace_location"_s)->trigger();
    QTRY_VERIFY(navigator->lineEdit()->hasFocus());
    navigator->lineEdit()->setText(child.toLocalFile());
    action(window, u"activate_tab_1"_s)->trigger();
    QTRY_VERIFY(!window.activeViewContainer()->urlNavigator()->isUrlEditable());
    QCOMPARE(window.activeViewContainer()->url(), child);
    action(window, u"activate_tab_0"_s)->trigger();
    QCOMPARE(window.activeViewContainer(), first);
    QVERIFY(!navigator->isUrlEditable());
    QCOMPARE(first->url(), parent);

    action(window, u"split_view_menu"_s)->trigger();
    auto *other = window.activeViewContainer();
    QVERIFY(other != first);
    action(window, u"replace_location"_s)->trigger();
    QTRY_VERIFY(other->urlNavigator()->lineEdit()->hasFocus());
    other->urlNavigator()->lineEdit()->setText(child.toLocalFile());
    first->view()->setFocus();
    QTRY_VERIFY(!other->urlNavigator()->isUrlEditable());
    QCOMPARE(window.activeViewContainer(), first);
    QCOMPARE(other->url(), parent);
    QVERIFY(first->view()->isAncestorOf(QApplication::focusWidget()) || first->view()->hasFocus());
}

void RibbonIntegrationTest::navigationPaneVisibility()
{
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install the Ribbon plugin to exercise the Navigation pane menu.");
    }

    const auto home = QUrl::fromLocalFile(QDir::homePath());
    window.openDirectories({home}, false);
    window.resize(1260, 650);
    window.show();

    QTRY_VERIFY(window.findChild<QToolButton *>(u"ribbon_panes"_s));
    auto *button = window.findChild<QToolButton *>(u"ribbon_panes"_s);
    auto *places = window.findChild<QDockWidget *>(u"placesDock"_s);
    QVERIFY(!window.findChild<QDockWidget *>(u"foldersDock"_s));
    QVERIFY(!window.actionCollection()->action(u"show_folders_panel"_s));
    QVERIFY(button && button->menu() && places);
    auto *list = qobject_cast<QListView *>(places->widget());
    auto *model = WinixExplorerPlacesModelSingleton::instance().placesModel();
    auto *menu = button->menu();
    const auto entries = menu->actions();
    QCOMPARE(entries.size(), 9);
    auto *pane = entries.first();
    QCOMPARE(pane->text(), u"Navigation pane"_s);
    QVERIFY(entries.at(1)->isSeparator());

    using enum KFilePlacesModel::GroupType;
    const auto groups = {PlacesType, RemoteType, RecentlySavedType, SearchForType, DevicesType, RemovableDevicesType, TagsType};
    qsizetype index = 2;
    for (const auto group : groups) {
        auto *entry = entries.at(index++);
        QVERIFY(entry->text().startsWith(u"Show "));
        QVERIFY(entry->isCheckable());
        const bool initiallyHidden = model->isGroupHidden(group);
        QCOMPARE(entry->isChecked(), !initiallyHidden);
        entry->trigger();
        QCOMPARE(model->isGroupHidden(group), !initiallyHidden);
        model->setGroupHidden(group, initiallyHidden);
        QCOMPARE(entry->isChecked(), !initiallyHidden);
    }

    QVERIFY(pane->isCheckable());
    QVERIFY(list);
    places->show();
    QVERIFY(pane->isChecked());
    auto *showPlaces = action(window, u"ribbon_show_places"_s);
    auto *showRemote = action(window, u"ribbon_show_remote"_s);
    QCOMPARE(entries.at(2), showPlaces);
    QCOMPARE(entries.at(3), showRemote);
    const auto rowFor = [list](const QUrl &url) {
        for (int row = 0; row < list->model()->rowCount(); ++row) {
            if (list->model()->index(row, 0).data(KFilePlacesModel::UrlRole).toUrl() == url) {
                return row;
            }
        }
        return -1;
    };
    const QUrl network(u"remote:/"_s);
    QTRY_VERIFY(rowFor(home) >= 0 && rowFor(network) >= 0);
    QTRY_VERIFY(!list->isRowHidden(rowFor(home)) && !list->isRowHidden(rowFor(network)));

    showPlaces->trigger();
    QTRY_VERIFY(list->isRowHidden(rowFor(home)));
    QVERIFY(places->isVisible() && !list->isRowHidden(rowFor(network)));

    QTimer::singleShot(0, menu, [menu, pane] {
        menu->setActiveAction(pane);
        QTest::keyClick(menu, Qt::Key_Return);
        menu->close();
    });
    button->showMenu();
    QVERIFY(places->isHidden());
    QVERIFY(!pane->isChecked());
    QVERIFY(!showPlaces->isChecked() && showRemote->isChecked());
    pane->trigger();
    QVERIFY(pane->isChecked() && places->isVisible());
    QVERIFY(list->isRowHidden(rowFor(home)));

    WinixExplorerMainWindow other;
    other.openDirectories({home}, false);
    other.show();
    auto *otherPlaces = action(other, u"ribbon_show_places"_s);
    QVERIFY(otherPlaces && !otherPlaces->isChecked());
    otherPlaces->trigger();
    QTRY_VERIFY(!list->isRowHidden(rowFor(home)));
    QVERIFY(showPlaces->isChecked());

    places->hide();
    QVERIFY(!pane->isChecked());
    action(window, u"show_places_panel"_s)->trigger();
    QVERIFY(pane->isChecked() && places->isVisible());
}

void RibbonIntegrationTest::independentGrouping()
{
    QTemporaryDir directory;
    QTemporaryDir otherDirectory;
    QVERIFY(directory.isValid() && otherDirectory.isValid());
    const QUrl url = QUrl::fromLocalFile(directory.path());
    const QUrl otherUrl = QUrl::fromLocalFile(otherDirectory.path());
    const QDate today = QDate::currentDate();
    const int daysSinceWeekStart = (today.dayOfWeek() + 7 - QLocale().firstDayOfWeek()) % 7;
    const QDate lastWeek = today.addDays(-daysSinceWeekStart - 7);
    const QList<QPair<QString, QDate>> files{{u"Zulu.txt"_s, lastWeek}, {u"Alpha.txt"_s, lastWeek.addDays(1)}, {u"Today.txt"_s, today}};
    for (const auto &[name, date] : files) {
        QFile file(directory.filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QVERIFY(file.setFileTime(QDateTime(date, QTime(12, 0)), QFileDevice::FileModificationTime));
    }

    WinixExplorerMainWindow window;
    window.openDirectories({url}, false);
    window.show();
    auto *view = window.activeViewContainer()->view();
    QTRY_COMPARE(view->itemsCount(), 3);
    view->setSortRole("text");
    view->setSortOrder(Qt::AscendingOrder);

    auto *hostMenu = action(window, u"group_by"_s)->menu();
    auto *menu = ribbonLoaded(window) ? action(window, u"ribbon_group_by"_s)->menu() : hostMenu;
    QVERIFY(menu);
    // Ribbon arranges the original criteria in its own sections.
    for (auto *criterion : hostMenu->actions()) {
        if (!criterion->isSeparator()) {
            QVERIFY(menu->actions().contains(criterion));
        }
    }
    const auto actions = menu->actions();
    const auto modified = std::find_if(actions.cbegin(), actions.cend(), [](const QAction *action) {
        return action->data().toByteArray() == "modificationtime";
    });
    QVERIFY(modified != actions.cend());
    (*modified)->trigger();
    QCOMPARE(view->groupRole(), QByteArray("modificationtime"));
    QCOMPARE(view->sortRole(), QByteArray("text"));
    QVERIFY((*modified)->isChecked());

    auto names = [](WinixExplorerView *view) {
        QStringList names;
        for (const KFileItem &item : view->items()) {
            names.append(item.name());
        }
        return names;
    };
    QCOMPARE(names(view), (QStringList{u"Today.txt"_s, u"Alpha.txt"_s, u"Zulu.txt"_s}));
    action(window, u"descending"_s)->trigger();
    QCOMPARE(names(view), (QStringList{u"Today.txt"_s, u"Zulu.txt"_s, u"Alpha.txt"_s}));

    view->setUrl(otherUrl);
    QCOMPARE(view->groupRole(), QByteArray("modificationtime"));
    view->setUrl(url);
    QTRY_COMPARE(view->itemsCount(), 3);
    QCOMPARE(view->groupRole(), QByteArray("modificationtime"));
    QCOMPARE(view->sortOrder(), Qt::DescendingOrder);
    QCOMPARE(names(view), (QStringList{u"Today.txt"_s, u"Zulu.txt"_s, u"Alpha.txt"_s}));

    actions.first()->trigger();
    QVERIFY(!view->groupedSorting());
    QCOMPARE(names(view), (QStringList{u"Zulu.txt"_s, u"Today.txt"_s, u"Alpha.txt"_s}));
}

void RibbonIntegrationTest::collapsedGrouping_data()
{
    QTest::addColumn<int>("mode");
    QTest::newRow("icons") << int(WinixExplorerView::IconsView);
    QTest::newRow("details") << int(WinixExplorerView::ExplorerDetailsView);
    QTest::newRow("details-tree") << int(WinixExplorerView::DetailsView);
    QTest::newRow("list") << int(WinixExplorerView::CompactView);
}

void RibbonIntegrationTest::collapsedGrouping()
{
    QFETCH(int, mode);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QUrl url = QUrl::fromLocalFile(directory.path());
    const auto createFile = [&](const QString &name, qint64 size) {
        QFile file(directory.filePath(name));
        return file.open(QIODevice::WriteOnly) && file.resize(size);
    };
    QVERIFY(createFile(u"Alpha.txt"_s, 1));
    QVERIFY(createFile(u"Zulu.txt"_s, 2));
    QVERIFY(createFile(u"Large.txt"_s, 12 * 1024 * 1024));

    WinixExplorerMainWindow window;
    window.resize(1100, 650);
    window.openDirectories({url}, false);
    window.show();
    window.QWidget::activateWindow();
    auto *view = window.activeViewContainer()->view();
    const auto resetGrouping = qScopeGuard([view] { view->setGroupRole({}); });
    view->setViewMode(WinixExplorerView::Mode(mode));
    view->setSortRole("text");
    view->setSortOrder(Qt::AscendingOrder);
    view->setGroupRole("size");
    QTRY_COMPARE(view->itemsCount(), 3);

    auto *container = view->findChild<KItemListContainer *>();
    auto *graphics = static_cast<QGraphicsView *>(container->viewport());
    auto *list = container->controller()->view();
    auto headerFor = [list](const QString &label) -> KItemListGroupHeader * {
        for (auto *child : list->childItems()) {
            auto *header = dynamic_cast<KItemListGroupHeader *>(child);
            if (header && header->isVisible() && header->data().toString() == label) {
                return header;
            }
        }
        return nullptr;
    };
    auto clickHeader = [&](const QString &label) {
        auto *header = headerFor(label);
        QVERIFY(header);
        const QPoint position = graphics->mapFromScene(header->mapToScene(header->titleRect().center()));
        QVERIFY(graphics->viewport()->rect().contains(position));
        QTest::mouseClick(graphics->viewport(), Qt::LeftButton, Qt::NoModifier, position);
    };
    const auto names = [&] {
        QStringList result;
        for (const auto &item : view->items()) {
            result.append(item.name());
        }
        return result;
    };

    QTRY_VERIFY(headerFor(u"Small"_s));
    QTRY_VERIFY(headerFor(u"Big"_s));
    const QRectF expandedBigHeader = headerFor(u"Big"_s)->geometry();
    clickHeader(u"Small"_s);
    QTRY_VERIFY(list->itemRect(0).isEmpty() && list->itemRect(1).isEmpty());
    QVERIFY(!list->itemRect(2).isEmpty());
    if (mode != WinixExplorerView::CompactView) {
        const auto *smallHeader = headerFor(u"Small"_s);
        const auto *bigHeader = headerFor(u"Big"_s);
        QVERIFY(smallHeader && bigHeader);
        QVERIFY(bigHeader->geometry().top() < expandedBigHeader.top());
        QCOMPARE(smallHeader->geometry().bottom(), bigHeader->geometry().top());
    }

    action(window, u"descending"_s)->trigger();
    QCOMPARE(names(), (QStringList{u"Zulu.txt"_s, u"Alpha.txt"_s, u"Large.txt"_s}));
    QVERIFY(list->itemRect(0).isEmpty() && list->itemRect(1).isEmpty());
    QVERIFY(headerFor(u"Small"_s)->isCollapsed());
#ifndef QT_NO_ACCESSIBILITY
    auto *accessibleHeader = QAccessible::queryAccessibleInterface(headerFor(u"Small"_s));
    QVERIFY(accessibleHeader && accessibleHeader->state().collapsed);
    QCOMPARE(accessibleHeader->text(QAccessible::Name), u"Small"_s);
#endif

    clickHeader(u"Big"_s);
    QTRY_COMPARE(list->firstVisibleIndex(), -1);
    const auto *smallHeader = headerFor(u"Small"_s);
    const auto *bigHeader = headerFor(u"Big"_s);
    QVERIFY(smallHeader && bigHeader);
    if (mode != WinixExplorerView::CompactView) {
        QCOMPARE(smallHeader->geometry().height(), bigHeader->geometry().height());
        QCOMPARE(smallHeader->geometry().bottom(), bigHeader->geometry().top());
    }
    QTRY_VERIFY(window.isActiveWindow());
    QTest::keyClick(graphics->viewport(), Qt::Key_A, Qt::ControlModifier);
    QTRY_COMPARE(view->selectedItems().count(), 3);
    QCOMPARE(list->firstVisibleIndex(), -1);

    QVERIFY(createFile(u"New.txt"_s, 3));
    QTRY_COMPARE(view->itemsCount(), 4);
    QVERIFY(headerFor(u"Small"_s) && headerFor(u"Big"_s));
    QCOMPARE(list->firstVisibleIndex(), -1);
    QCOMPARE(names(), (QStringList{u"Zulu.txt"_s, u"New.txt"_s, u"Alpha.txt"_s, u"Large.txt"_s}));

    clickHeader(u"Small"_s);
    QTRY_COMPARE(list->firstVisibleIndex(), 0);
    QVERIFY(!list->itemRect(1).isEmpty());
    QVERIFY(list->itemRect(3).isEmpty());
    QVERIFY(headerFor(u"Big"_s));

    QTest::keyClick(container, Qt::Key_Space);
    QTRY_COMPARE(list->firstVisibleIndex(), -1);
    QVERIFY(headerFor(u"Small"_s)->isCollapsed());
    QTest::keyClick(container, Qt::Key_Return);
    QTRY_COMPARE(list->firstVisibleIndex(), 0);

    view->setGroupRole("text");
    QVERIFY(!list->itemRect(3).isEmpty());
}

void RibbonIntegrationTest::searchFieldResize_data()
{
    QTest::addColumn<bool>("rightToLeft");
    QTest::addColumn<bool>("searchBeforeAddress");
    QTest::newRow("ltr") << false << false;
    QTest::newRow("rtl") << true << false;
    QTest::newRow("search-first-ltr") << false << true;
    QTest::newRow("search-first-rtl") << true << true;
}

void RibbonIntegrationTest::searchFieldResize()
{
    QFETCH(bool, rightToLeft);
    QFETCH(bool, searchBeforeAddress);
    const auto previousDirection = QApplication::layoutDirection();
    const auto restoreDirection = qScopeGuard([previousDirection] { QApplication::setLayoutDirection(previousDirection); });
    QApplication::setLayoutDirection(rightToLeft ? Qt::RightToLeft : Qt::LeftToRight);

    auto settings = KSharedConfig::openConfig()->group("Ribbon");
    const bool hadWidth = settings.hasKey("SearchBoxWidth");
    const auto previousWidth = settings.readEntry("SearchBoxWidth", QString());
    const auto restoreWidth = qScopeGuard([&settings, hadWidth, previousWidth] {
        if (hadWidth) {
            settings.writeEntry("SearchBoxWidth", previousWidth);
        } else {
            settings.deleteEntry("SearchBoxWidth");
        }
        settings.sync();
    });
    settings.deleteEntry("SearchBoxWidth");
    settings.sync();
    const auto savedWidth = [] {
        const KConfig config(u"winixexplorerrc"_s, KConfig::SimpleConfig);
        return config.group("Ribbon").readEntry("SearchBoxWidth", 202);
    };

    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install the Ribbon plugin to exercise the search field resize handle.");
    }
    auto *toolbar = window.toolBar();
    auto *searchAction = action(window, u"ribbon_search_box"_s);
    auto *addressAction = action(window, u"url_navigators"_s);
    if (searchBeforeAddress) {
        toolbar->removeAction(searchAction);
        toolbar->insertAction(addressAction, searchAction);
        QEvent restyle(QEvent::PaletteChange);
        QApplication::sendEvent(&window, &restyle);
    }
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    window.openDirectories({QUrl::fromLocalFile(directory.path())}, false);
    window.resize(1260, 650);
    window.show();

    const auto *field = toolbar->widgetForAction(searchAction);
    QVERIFY(field);
    auto *search = field->findChild<QLineEdit *>(u"ribbonSearchBox"_s);
    auto *address = toolbar->widgetForAction(addressAction);
    auto *addressEdgeWidget = searchBeforeAddress ? address : toolbar->widgetForAction(action(window, u"ribbon_copy_folder_path"_s));
    QVERIFY(search && address && addressEdgeWidget);
    QTRY_VERIFY(search->isVisible() && addressEdgeWidget->isVisible());
    const bool growsToRight = rightToLeft != searchBeforeAddress;
    QTRY_COMPARE(search->width(), 202);
    const auto facingEdge = [toolbar](const QWidget *widget, bool right) {
        const QRect rect = widget->rect();
        return widget->mapTo(toolbar, QPoint(right ? rect.right() : rect.left(), rect.center().y()));
    };
    const auto searchEdge = [&] { return facingEdge(search, growsToRight); };
    const auto addressEdge = [&] { return facingEdge(addressEdgeWidget, !growsToRight); };
    const auto gap = [&] { return (searchEdge() + addressEdge()) / 2; };
    QWidget *handle = nullptr;
    QTRY_VERIFY((handle = toolbar->childAt(gap())) && handle->objectName() == u"ribbonSearchResizeHandle");
    QCOMPARE(handle->cursor().shape(), Qt::SizeHorCursor);
    QTRY_COMPARE(toolbar->childAt(searchEdge()), handle);
    QTRY_COMPARE(toolbar->childAt(addressEdge()), handle);
    QVERIFY(toolbar->childAt(searchEdge() + QPoint(growsToRight ? -5 : 5, 0)) != handle);
    QVERIFY(toolbar->childAt(addressEdge() + QPoint(growsToRight ? 5 : -5, 0)) != handle);

    const auto drag = [&](const QPoint &start, int widthDelta, int expectedWidth) {
        const int beforeDrag = savedWidth();
        QTRY_COMPARE(toolbar->childAt(start), handle);
        const QPoint press = handle->mapFrom(toolbar, start);
        const QPoint global = toolbar->mapToGlobal(start + QPoint(growsToRight ? widthDelta : -widthDelta, 0));
        {
            QTest::mousePress(handle, Qt::LeftButton, Qt::NoModifier, press);
            const auto release = qScopeGuard([handle] { QTest::mouseRelease(handle, Qt::LeftButton); });
            QMouseEvent move(QEvent::MouseMove, handle->mapFromGlobal(global), global, Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(handle, &move);
            QTRY_COMPARE(search->width(), expectedWidth);
            QCOMPARE(savedWidth(), beforeDrag);
        }
        QCOMPARE(savedWidth(), expectedWidth);
    };

    QVERIFY(QTest::qWaitForWindowActive(&window));
    QTest::mouseClick(window.windowHandle(), Qt::LeftButton, Qt::NoModifier, search->mapTo(&window, search->rect().center()));
    QTRY_VERIFY(search->hasFocus());
    search->setText(u"in-progress query"_s);
    drag(gap(), 87, 289);
    QVERIFY(search->hasFocus());
    QCOMPARE(search->text(), u"in-progress query"_s);
    drag(searchEdge(), 900, 480);
    window.resize(760, 650);
    QTRY_VERIFY(search->isVisible() && address->isVisible() && search->width() < 480);
    QVERIFY(search->width() >= 120);
    QTest::mouseClick(handle, Qt::LeftButton);
    QCOMPARE(savedWidth(), 480);
    window.resize(1260, 650);
    QTRY_COMPARE(search->width(), 480);
    const int addressAtMaximumSearchWidth = address->width();
    drag(addressEdge(), -900, 120);
    QTRY_VERIFY(address->width() > addressAtMaximumSearchWidth);

    WinixExplorerMainWindow reopened;
    reopened.openDirectories({QUrl::fromLocalFile(directory.path())}, false);
    reopened.resize(1260, 650);
    reopened.show();
    const auto *reopenedSearch = reopened.findChild<QLineEdit *>(u"ribbonSearchBox"_s);
    QVERIFY(reopenedSearch);
    QTRY_COMPARE(reopenedSearch->width(), 120);
}

void RibbonIntegrationTest::viewAndSearch()
{
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install the Ribbon plugin to exercise the new controls.");
    }
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QFile file(directory.filePath(u"ribbon-needle.txt"_s));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();
    window.openDirectories({QUrl::fromLocalFile(directory.path())}, false);
    window.resize(1260, 650);
    window.show();

    auto *tabs = window.findChild<QTabBar *>(u"ribbonTabs"_s);
    QCOMPARE(tabs->count(), 4);
    QCOMPARE(tabs->currentIndex(), 3);

    auto *view = window.activeViewContainer()->view();
    QTRY_VERIFY(window.findChild<QToolButton *>(u"explorer_details"_s));
    auto *details = window.findChild<QToolButton *>(u"explorer_details"_s);
    QVERIFY(details->isVisible());
    details->click();
    QCOMPARE(view->viewMode(), WinixExplorerView::ExplorerDetailsView);
    QVERIFY(details->isChecked());
    QVERIFY(action(window, u"ribbon_fit_columns"_s)->isEnabled());

    auto *detailsKde = window.findChild<QToolButton *>(u"details"_s);
    QVERIFY(detailsKde && detailsKde->isVisible());
    detailsKde->click();
    QCOMPARE(view->viewMode(), WinixExplorerView::DetailsView);
    QVERIFY(detailsKde->isChecked());
    QVERIFY(!details->isChecked());
    QVERIFY(action(window, u"ribbon_fit_columns"_s)->isEnabled());

    auto *hidden = window.findChild<QCheckBox *>(u"show_hidden_files"_s);
    QVERIFY(hidden);
    const bool wasHiddenShown = view->hiddenFilesShown();
    hidden->click();
    QCOMPARE(view->hiddenFilesShown(), !wasHiddenShown);

    auto *tiles = window.findChild<QToolButton *>(u"ribbon_tiles"_s);
    auto *contentLayout = window.findChild<QToolButton *>(u"ribbon_content"_s);
    QVERIFY(tiles && tiles->isEnabled());
    QVERIFY(contentLayout && contentLayout->isEnabled());
    tiles->click();
    QCOMPARE(view->viewMode(), WinixExplorerView::TilesView);
    QVERIFY(tiles->isChecked());
    QVERIFY(!detailsKde->isChecked());
    QVERIFY(!action(window, u"ribbon_fit_columns"_s)->isEnabled());
    contentLayout->click();
    QCOMPARE(view->viewMode(), WinixExplorerView::ContentView);
    QVERIFY(contentLayout->isChecked());
    QVERIFY(!tiles->isChecked());
    QVERIFY(!action(window, u"additional_info"_s)->isEnabled());
    auto *list = window.findChild<QToolButton *>(u"compact"_s);
    QVERIFY(list);
    list->click();
    QCOMPARE(view->viewMode(), WinixExplorerView::CompactView);
    QVERIFY(!action(window, u"ribbon_fit_columns"_s)->isEnabled());

    auto *search = window.findChild<QLineEdit *>(u"ribbonSearchBox"_s);
    QVERIFY(search);
    QVERIFY(QTest::qWaitForWindowActive(&window));
    QTest::mouseClick(window.windowHandle(), Qt::LeftButton, Qt::NoModifier, search->mapTo(&window, search->rect().center()));
    QTRY_VERIFY(search->hasFocus());
    QTest::keyClicks(search, "ribbon-needle");
    QTest::keyClick(window.windowHandle(), Qt::Key_Return);
    QTRY_VERIFY(window.activeViewContainer()->isSearchModeEnabled());
    QTRY_COMPARE(window.activeViewContainer()->searchText(), u"ribbon-needle"_s);
    QTRY_COMPARE(view->viewMode(), WinixExplorerView::ExplorerDetailsView);
    QTRY_COMPARE(tabs->count(), 5);
    QCOMPARE(tabs->tabText(4), u"Search Tools"_s);
    QCOMPARE(tabs->currentIndex(), 4);
    QCOMPARE(search->text(), u"ribbon-needle"_s);
    const auto *nativeSearch = window.activeViewContainer()->findChild<WinixExplorerSearchBox *>();
    QVERIFY(nativeSearch && nativeSearch->isHidden());

    auto *tools = window.findChild<QWidget *>(u"ribbonSearchTools"_s);
    QVERIFY(tools && tools->isVisible());
    const auto buttons = tools->findChildren<QToolButton *>();
    const auto button = [&buttons](QStringView text) -> QToolButton * {
        const auto found = std::find_if(buttons.cbegin(), buttons.cend(), [text](const auto *entry) { return entry->text().startsWith(text); });
        return found == buttons.cend() ? nullptr : *found;
    };
    auto *filename = button(u"Filename");
    auto *content = button(u"Content");
    auto *fromHere = button(u"From Here");
    auto *yourFiles = button(u"Your files");
    auto *save = button(u"Save Search");
    auto *close = button(u"Close Search");
    QVERIFY(filename && content && fromHere && yourFiles);
    QVERIFY(save);
    QVERIFY(close);
    QVERIFY(filename->isChecked() && fromHere->isChecked() && save->isEnabled());
    QTRY_COMPARE(view->itemsCount(), 1);

    tabs->setCurrentIndex(3);
    QVERIFY(tools->isHidden());
    QVERIFY(nativeSearch->isHidden());
    QVERIFY(window.activeViewContainer()->isSearchModeEnabled());
    tabs->setCurrentIndex(4);
    QVERIFY(tools->isVisible());
    content->click();
    QTRY_COMPARE(view->url().scheme(), u"winixexplorersearch"_s);
    QVERIFY(filename->isChecked() && content->isChecked());
    QTRY_COMPARE(view->itemsCount(), 1); // Empty file matches its name, without duplicate entries.
    filename->click();
    QTRY_COMPARE(QUrlQuery(view->url()).queryItemValue(u"checkContent"_s), u"yes"_s);
    QVERIFY(!filename->isChecked() && content->isChecked());
    QTRY_COMPARE(view->itemsCount(), 0);
    filename->click();
    content->click();
    QTRY_VERIFY(!QUrlQuery(view->url()).hasQueryItem(u"checkContent"_s));
    QTRY_COMPARE(view->itemsCount(), 1);
    close->click();
    QTRY_VERIFY(!window.activeViewContainer()->isSearchModeEnabled());
    QCOMPARE(view->url(), QUrl::fromLocalFile(directory.path()));
    QVERIFY(search->text().isEmpty());
    QCOMPARE(tabs->count(), 4);

    action(window, u"edit_find"_s)->trigger();
    QTRY_VERIFY(search->hasFocus());
    QCOMPARE(tabs->currentIndex(), 4);
    QVERIFY(nativeSearch->isHidden());
    yourFiles->click();
    QCOMPARE(window.activeViewContainer()->searchPath(), QUrl::fromLocalFile(QDir::homePath()));
    fromHere->click();
    QCOMPARE(window.activeViewContainer()->searchPath(), QUrl::fromLocalFile(directory.path()));
    QTest::keyClick(search, Qt::Key_Escape);
    QTRY_VERIFY(!window.activeViewContainer()->isSearchModeEnabled());
}

void RibbonIntegrationTest::searchVisualLayout_data()
{
    QTest::addColumn<bool>("dark");
    QTest::addColumn<bool>("rtl");
    QTest::addColumn<bool>("indexed");
    QTest::newRow("light") << false << false << false;
    QTest::newRow("dark") << true << false << false;
    QTest::newRow("rtl") << false << true << false;
    QTest::newRow("indexed-light") << false << false << true;
    QTest::newRow("indexed-dark") << true << false << true;
    QTest::newRow("indexed-rtl") << false << true << true;
}

void RibbonIntegrationTest::searchVisualLayout()
{
    QFETCH(bool, dark);
    QFETCH(bool, rtl);
    QFETCH(bool, indexed);
    const auto originalPalette = qApp->palette();
    const auto originalDirection = qApp->layoutDirection();
    const auto restoreAppearance = qScopeGuard([&] {
        qApp->setPalette(originalPalette);
        qApp->setLayoutDirection(originalDirection);
    });
    qApp->setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
    if (dark) {
        auto palette = originalPalette;
        palette.setColor(QPalette::Window, QColor("#202020"));
        palette.setColor(QPalette::Base, QColor("#181818"));
        palette.setColor(QPalette::Button, QColor("#202020"));
        palette.setColor(QPalette::WindowText, QColor("#eeeeee"));
        palette.setColor(QPalette::Text, QColor("#eeeeee"));
        palette.setColor(QPalette::ButtonText, QColor("#eeeeee"));
        palette.setColor(QPalette::PlaceholderText, QColor("#a0a0a0"));
        palette.setColor(QPalette::Mid, QColor("#444444"));
        palette.setColor(QPalette::Disabled, QPalette::WindowText, QColor("#777777"));
        palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#777777"));
        qApp->setPalette(palette);
    } else {
        auto palette = originalPalette;
        palette.setColor(QPalette::Window, QColor("#f3f3f3"));
        palette.setColor(QPalette::Base, QColor("#ffffff"));
        palette.setColor(QPalette::Button, QColor("#f3f3f3"));
        palette.setColor(QPalette::WindowText, QColor("#202020"));
        palette.setColor(QPalette::Text, QColor("#202020"));
        palette.setColor(QPalette::ButtonText, QColor("#202020"));
        palette.setColor(QPalette::PlaceholderText, QColor("#666666"));
        palette.setColor(QPalette::Mid, QColor("#cccccc"));
        palette.setColor(QPalette::Disabled, QPalette::WindowText, QColor("#999999"));
        palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#999999"));
        qApp->setPalette(palette);
    }
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    auto indexConfig = KSharedConfig::openConfig(u"baloofilerc"_s);
    KConfigGroup basic(indexConfig, u"Basic Settings"_s);
    KConfigGroup general(indexConfig, u"General"_s);
    const auto savedBasic = basic.entryMap();
    const auto savedGeneral = general.entryMap();
    const auto restoreIndexing = qScopeGuard([&] {
        basic.deleteGroup();
        general.deleteGroup();
        for (auto it = savedBasic.cbegin(); it != savedBasic.cend(); ++it) {
            basic.writeEntry(it.key(), it.value());
        }
        for (auto it = savedGeneral.cbegin(); it != savedGeneral.cend(); ++it) {
            general.writeEntry(it.key(), it.value());
        }
        indexConfig->sync();
    });
    basic.writeEntry("Indexing-Enabled", indexed);
    general.writeEntry("folders", QStringList{directory.path()});
    general.writeEntry("exclude folders", QStringList{});
    indexConfig->sync();
    Baloo::IndexerConfig indexing;
    QCOMPARE(indexing.fileIndexingEnabled(), indexed);
    if (indexed) {
        QVERIFY(indexing.shouldBeIndexed(directory.path()));
    }
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install Ribbon to exercise the visual Search page.");
    }
    window.setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
    window.openDirectories({QUrl::fromLocalFile(directory.path())}, false);
    window.resize(1600, 650);
    window.show();
    action(window, u"edit_find"_s)->trigger();
    auto *tabs = window.findChild<QTabBar *>(u"ribbonTabs"_s);
    QVERIFY(tabs);
    QTRY_COMPARE(tabs->currentIndex(), 4);
    auto *native = window.findChild<QWidget *>(u"ribbonSearchTools"_s);
    QTRY_VERIFY(native && native->isVisible());
    auto *page = window.findChild<QWidget *>(u"ribbonPage"_s);
    QVERIFY(page);
    const QStringList ids{
        u"current_folder"_s, u"all_subfolders"_s, u"again_in"_s, u"date_modified"_s, u"kind"_s, u"size"_s,
        u"other_properties"_s, u"recent"_s, u"advanced"_s, u"save"_s, u"open_location"_s, u"close"_s,
    };
    for (const auto &id : ids) {
        auto *button = window.findChild<QToolButton *>(u"ribbon_search_"_s + id);
        QVERIFY2(!button || !button->isVisible(), qPrintable(id));
        auto *source = action(window, u"ribbon_search_"_s + id);
        QVERIFY(source && source->property("ribbonVisualOnly").toBool());
        QVERIFY(!source->isVisible());
        QVERIFY(!source->isEnabled());
    }
    auto *filename = native->findChild<QToolButton *>(u"searchFilename"_s);
    auto *content = native->findChild<QToolButton *>(u"searchContent"_s);
    QVERIFY(filename && content && filename->isEnabled() && content->isEnabled());
    auto *refine = native->findChild<QWidget *>(u"ribbonSearchRefine"_s);
    QVERIFY(refine);
    QVERIFY(refine->isVisible());
    const auto selectors = refine->findChildren<QComboBox *>();
    QCOMPARE(selectors.size(), 3);
    for (auto *selector : selectors) {
        QVERIFY(!selector->isVisible());
    }
    for (const auto &id : {u"searchFilterType"_s, u"searchFilterDate"_s, u"searchFilterRating"_s, u"searchFilterTags"_s}) {
        auto *button = refine->findChild<QToolButton *>(id);
        QTRY_VERIFY2(button && button->isVisible(), qPrintable(id));
        QCOMPARE(button->toolButtonStyle(), Qt::ToolButtonTextUnderIcon);
        QCOMPARE(button->iconSize(), QSize(24, 24));
        QVERIFY(!button->icon().isNull());
        QVERIFY(button->height() >= 57);
        QVERIFY(button->menu());
        QCOMPARE(button->popupMode(), QToolButton::InstantPopup);
        if (id != u"searchFilterTags") {
            QCOMPARE(button->isEnabled(), indexed);
            QVERIFY(!button->menu()->actions().isEmpty());
            QVERIFY(button->menu()->actions().first()->isChecked());
        }
        if (!indexed) {
            QVERIFY(!button->isEnabled());
            QVERIFY(button->toolTip().contains(u"indexing"));
        }
    }
    for (const auto &id : {u"searchFilename"_s, u"searchContent"_s, u"searchFromHere"_s, u"searchYourFiles"_s, u"searchSave"_s, u"searchClose"_s}) {
        auto *button = native->findChild<QToolButton *>(id);
        QTRY_VERIFY2(button && button->isVisible(), qPrintable(id));
        QVERIFY(!button->icon().isNull());
        QCOMPARE(button->toolButtonStyle(), Qt::ToolButtonTextUnderIcon);
        QCOMPARE(button->iconSize(), QSize(24, 24));
        QVERIFY(button->height() >= 57);
        QVERIFY(page->rect().contains(QRect(button->mapTo(page, QPoint()), button->size())));
    }
    QCOMPARE(page->layoutDirection(), window.layoutDirection());
    const auto capture = qEnvironmentVariable("WINIXEXPLORER_RIBBON_CAPTURES");
    if (!capture.isEmpty()) {
        QDir().mkpath(capture);
        QVERIFY(window.grab().save(QDir(capture).filePath(QStringLiteral("search-%1.png").arg(QString::fromLatin1(QTest::currentDataTag())))));
        QVERIFY(page->grab().save(QDir(capture).filePath(QStringLiteral("commands-%1.png").arg(QString::fromLatin1(QTest::currentDataTag())))));
    }
    // Exercise a narrow command viewport even if the host enforces a wider window.
    const auto maximumWidth = page->maximumWidth();
    page->setMaximumWidth(300);
    window.resize(760, 500);
    QTRY_VERIFY(filename->isVisible());
    QTRY_VERIFY(!native->findChild<QToolButton *>(u"searchClose"_s)->isVisible());
    for (auto *button : native->findChildren<QToolButton *>()) {
        if (button->isVisible()) {
            QVERIFY(page->rect().contains(QRect(button->mapTo(page, QPoint()), button->size())));
        }
    }
    QVERIFY(!window.findChild<QWidget *>(u"ribbonCommandScroll"_s));
    page->setMaximumWidth(maximumWidth);
    window.resize(2000, 650);
    QTRY_VERIFY(native->isVisible());
    QTRY_VERIFY(native->findChild<QToolButton *>(u"searchClose"_s)->isVisible());
    QVERIFY(page->rect().contains(QRect(native->mapTo(page, QPoint()), native->size())));
}

void RibbonIntegrationTest::compactDetailsDensity()
{
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install the Ribbon plugin to exercise the Compact view control.");
    }

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    for (const auto &name : {u"alpha.txt"_s, u"beta.txt"_s}) {
        QFile file(directory.filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
    }
    const auto url = QUrl::fromLocalFile(directory.path());
    window.openDirectories({url}, false);
    window.resize(1260, 650);
    window.show();

    auto *view = window.activeViewContainer()->view();
    auto *list = view->findChild<KItemListContainer *>()->controller()->view();
    QTRY_COMPARE(view->itemsCount(), 2);
    auto *button = window.findChild<QToolButton *>(u"ribbon_compact_density"_s);
    QVERIFY(button && button->isVisible() && button->isCheckable());
    const auto restore = qScopeGuard([view, button] {
        view->setViewMode(WinixExplorerView::ExplorerDetailsView);
        if (button->isChecked()) {
            button->click();
        }
    });

    view->setViewMode(WinixExplorerView::ExplorerDetailsView);
    QVERIFY(button->isEnabled());
    QVERIFY(!button->isChecked());
    QTRY_COMPARE(list->itemRect(1).top() - list->itemRect(0).bottom(), 10);
    const auto rowHeight = list->itemRect(0).height();
    const auto roles = view->visibleRoles();
    view->selectAll();

    WinixExplorerMainWindow secondWindow;
    secondWindow.openDirectories({url}, false);
    auto *secondView = secondWindow.activeViewContainer()->view();
    auto *secondList = secondView->findChild<KItemListContainer *>()->controller()->view();
    auto *secondCompact = action(secondWindow, u"ribbon_compact_density"_s);
    QVERIFY(secondCompact);
    secondView->setViewMode(WinixExplorerView::ExplorerDetailsView);

    button->click();
    QVERIFY(button->isChecked());
    QVERIFY(secondCompact->isChecked());
    QCOMPARE(secondList->styleOption().verticalMargin, 4);
    QTRY_COMPARE(list->itemRect(1).top() - list->itemRect(0).bottom(), 4);
    QCOMPARE(list->itemRect(0).height(), rowHeight);
    QCOMPARE(view->visibleRoles(), roles);
    QCOMPARE(view->selectedItemsCount(), 2);

    const auto storedCompact = [] {
        const KConfig config(u"winixexplorerrc"_s, KConfig::SimpleConfig);
        return config.group("General").readEntry("CompactExplorerDetails", false);
    };
    QVERIFY(storedCompact());
    for (const auto mode : {WinixExplorerView::DetailsView, WinixExplorerView::CompactView, WinixExplorerView::IconsView}) {
        view->setViewMode(mode);
        QVERIFY(!button->isEnabled());
        QVERIFY(!button->isChecked());
        if (mode == WinixExplorerView::DetailsView) {
            QCOMPARE(list->styleOption().verticalMargin, 0);
        }
    }
    view->setViewMode(WinixExplorerView::ExplorerDetailsView);
    QVERIFY(button->isEnabled());
    QVERIFY(button->isChecked());
    QTRY_COMPARE(list->itemRect(1).top() - list->itemRect(0).bottom(), 4);

    window.openNewTabAndActivate(url);
    auto *otherTab = window.activeViewContainer()->view();
    QVERIFY(otherTab != view);
    otherTab->setViewMode(WinixExplorerView::DetailsView);
    QVERIFY(!button->isEnabled());
    action(window, u"activate_tab_0"_s)->trigger();
    QCOMPARE(window.activeViewContainer()->view(), view);
    QVERIFY(button->isEnabled());
    QVERIFY(button->isChecked());

    secondCompact->trigger();
    QVERIFY(!button->isChecked());
    QVERIFY(!storedCompact());
    QTRY_COMPARE(list->itemRect(1).top() - list->itemRect(0).bottom(), 10);
}

void RibbonIntegrationTest::previewAndDetailsPanes()
{
    WinixExplorerMainWindow window;
    window.openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
    window.resize(1260, 650);
    window.show();

    const auto previewId = u"show_winixpreview_panel"_s;
    const auto detailsId = u"show_information_panel"_s;
    auto *preview = window.findChild<QDockWidget *>(u"winixPreviewDock"_s);
    auto *details = window.findChild<QDockWidget *>(u"infoDock"_s);
    QCOMPARE(preview != nullptr, qEnvironmentVariableIsSet("WINIXEXPLORER_TEST_WINIXPREVIEW"));
    QVERIFY(details);
    details->hide();

    if (!ribbonLoaded(window)) {
        if (preview) {
            action(window, previewId)->trigger();
            action(window, detailsId)->trigger();
            QVERIFY(preview->isVisible() && details->isVisible());
        }
        return;
    }

    QTRY_VERIFY(window.findChild<QToolButton *>(previewId));
    auto *previewButton = window.findChild<QToolButton *>(previewId);
    auto *detailsButton = window.findChild<QToolButton *>(detailsId);
    QVERIFY(detailsButton && detailsButton->isEnabled());
    if (!preview) {
        QVERIFY(!previewButton->isEnabled());
        detailsButton->click();
        QVERIFY(details->isVisible() && detailsButton->isChecked());
        detailsButton->click();
        QVERIFY(details->isHidden() && !detailsButton->isChecked());
        return;
    }

    preview->hide();
    QVERIFY(previewButton->isEnabled());
    previewButton->click();
    QVERIFY(preview->isVisible() && previewButton->isChecked());
    QVERIFY(details->isHidden() && !detailsButton->isChecked());

    detailsButton->click();
    QVERIFY(details->isVisible() && detailsButton->isChecked());
    QVERIFY(preview->isHidden() && !previewButton->isChecked());

    previewButton->click();
    QVERIFY(preview->isVisible() && previewButton->isChecked());
    QVERIFY(details->isHidden() && !detailsButton->isChecked());
    previewButton->click();
    QVERIFY(preview->isHidden() && !previewButton->isChecked());
    QVERIFY(details->isHidden() && !detailsButton->isChecked());

    window.QWidget::activateWindow();
    QTRY_VERIFY(window.isActiveWindow());
    QTest::keyClick(&window, Qt::Key_F11);
    QVERIFY(details->isVisible() && detailsButton->isChecked());
    QTest::keyClick(&window, Qt::Key_F8);
    QVERIFY(preview->isVisible() && previewButton->isChecked());
    QVERIFY(details->isHidden() && !detailsButton->isChecked());

    // Repair both old simultaneous panes and the tab group created by Switch.
    for (const bool tabbed : {false, true}) {
        for (const bool closed : {false, true}) {
            QMainWindow legacyLayout;
            QList<QDockWidget *> legacyDocks;
            for (auto *dock : {preview, details}) {
                auto *legacyDock = new QDockWidget(&legacyLayout);
                legacyDock->setObjectName(dock->objectName());
                legacyLayout.addDockWidget(Qt::RightDockWidgetArea, legacyDock);
                legacyDocks.append(legacyDock);
            }
            if (tabbed) {
                legacyLayout.tabifyDockWidget(legacyDocks.first(), legacyDocks.last());
            }
            if (closed) {
                for (auto *dock : legacyDocks) {
                    dock->hide();
                }
            }
            WinixExplorerMainWindow restored;
            restored.resetAutoSaveSettings();
            restored.openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
            QVERIFY(restored.restoreState(legacyLayout.saveState()));
            restored.show();
            auto *restoredPreview = restored.findChild<QDockWidget *>(preview->objectName());
            auto *restoredDetails = restored.findChild<QDockWidget *>(details->objectName());
            QVERIFY(restoredPreview && restoredDetails);
            if (closed) {
                QTRY_VERIFY(restoredPreview->isHidden() && restoredDetails->isHidden());
            } else {
                QTRY_VERIFY(restoredPreview->isVisible() != restoredDetails->isVisible());
                QVERIFY(restoredPreview->isHidden() != restoredDetails->isHidden());
            }
            QTRY_VERIFY(!restored.tabifiedDockWidgets(restoredPreview).contains(restoredDetails));
            for (auto *tabs : restored.findChildren<QTabBar *>()) {
                if (tabs->parentWidget() == &restored) {
                    QTRY_VERIFY(!tabs->isVisible());
                }
            }
            QCOMPARE(action(restored, previewId)->isChecked(), restoredPreview->isVisible());
            QCOMPARE(action(restored, detailsId)->isChecked(), restoredDetails->isVisible());
            for (auto *dock : {restoredPreview, restoredDetails, restoredPreview, restoredDetails}) {
                if (!dock->toggleViewAction()->isChecked()) {
                    dock->toggleViewAction()->trigger();
                }
                QTRY_VERIFY(dock->isVisible());
                QVERIFY(action(restored, previewId)->isChecked() != action(restored, detailsId)->isChecked());
                QVERIFY(!restored.tabifiedDockWidgets(restoredPreview).contains(restoredDetails));
            }
        }
    }
}

void RibbonIntegrationTest::tilesAndContentLayouts()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QVERIFY(QDir(directory.path()).mkdir(u"Folder"_s));
    for (const auto &name : {u"Alpha.txt"_s, u"Beta with a long name that wraps to a second line.txt"_s, u"Gamma.txt"_s}) {
        QFile file(directory.filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QVERIFY(file.write("Layout fixture\n") > 0);
    }
    const auto url = QUrl::fromLocalFile(directory.path());
    WinixExplorerMainWindow window;
    window.openDirectories({url}, false);
    window.resize(1280, 700);
    window.show();

    auto *view = window.activeViewContainer()->view();
    auto *container = view->findChild<KItemListContainer *>();
    auto *list = container->controller()->view();
    auto *graphics = static_cast<QGraphicsView *>(container->viewport());
    auto *tiles = action(window, u"ribbon_tiles"_s);
    auto *content = action(window, u"ribbon_content"_s);
    QVERIFY(tiles && content);
    QTRY_COMPARE(view->itemsCount(), 4);
    view->setPreviewsShown(false);
    view->setGroupedSorting(false);
    view->setSortRole("text");
    view->setSortOrder(Qt::AscendingOrder);
    view->setSortFoldersFirst(true);

    tiles->trigger();
    QCOMPARE(view->viewMode(), WinixExplorerView::TilesView);
    QVERIFY(tiles->isChecked());
    QVERIFY(!list->isHeaderVisible());
    QTRY_COMPARE(list->itemRect(0).top(), list->itemRect(1).top());
    QVERIFY(list->itemRect(1).left() > list->itemRect(0).right());
    const int tileZoom = ZoomLevelInfo::zoomLevelForIconSize(QSize(64, 64));
    view->setZoomLevel(tileZoom);
    QTRY_COMPARE(list->styleOption().iconSize, 64);
    QCOMPARE(ViewProperties(url).viewMode(), WinixExplorerView::TilesView);

    content->trigger();
    QCOMPARE(view->viewMode(), WinixExplorerView::ContentView);
    QVERIFY(content->isChecked() && !tiles->isChecked());
    QVERIFY(!list->isHeaderVisible());
    QVERIFY(view->visibleRoles().contains("modificationtime"));
    QVERIFY(!action(window, u"additional_info"_s)->isEnabled());
    QCOMPARE(list->styleOption().iconSize, 32);
    QTRY_VERIFY(list->itemRect(1).top() >= list->itemRect(0).bottom());
    QTRY_VERIFY(qAbs(list->itemRect(0).width() - list->size().width()) < 2);
    const qreal wideRow = list->itemRect(0).width();

    window.resize(640, 630);
    QTRY_VERIFY(list->itemRect(0).width() < wideRow);
    QTRY_VERIFY(qAbs(list->itemRect(0).width() - list->size().width()) < 2);
    QTRY_VERIFY(list->itemRect(1).top() >= list->itemRect(0).bottom());
    QCOMPARE(container->horizontalScrollBar()->maximum(), 0);
    const auto secondRow = list->itemRect(1);
    const QPoint trailing = graphics->mapFromScene(list->mapToScene(QPointF(secondRow.right() - 10, secondRow.center().y())));
    QTest::mouseClick(graphics->viewport(), Qt::LeftButton, Qt::NoModifier, trailing);
    QTRY_COMPARE(view->selectedItemsCount(), 1);
    QCOMPARE(view->selectedItems().constFirst().name(), u"Alpha.txt"_s);
    view->renameSelectedItems();
    KItemListRoleEditor *editor = nullptr;
    QTRY_VERIFY((editor = graphics->findChild<KItemListRoleEditor *>()));
    QCOMPARE(editor->toPlainText(), u"Alpha.txt"_s);
    editor->setPlainText(u"Alpha renamed.txt"_s);
    QTest::keyClick(editor, Qt::Key_Return);
    QTRY_VERIFY(QFile::exists(directory.filePath(u"Alpha renamed.txt"_s)));

    view->setGroupRole("type");
    view->setGroupedSorting(true);
    view->setSortRole("text");
    QCOMPARE(view->sortRole(), QByteArray("text"));
    QTRY_VERIFY(list->itemRect(1).top() > list->itemRect(0).bottom());
    view->setGroupedSorting(false);

    QCOMPARE(ViewProperties(url).viewMode(), WinixExplorerView::ContentView);
    WinixExplorerMainWindow reopened;
    reopened.openDirectories({url}, false);
    auto *reopenedView = reopened.activeViewContainer()->view();
    QCOMPARE(reopenedView->viewMode(), WinixExplorerView::ContentView);
    QVERIFY(action(reopened, u"ribbon_content"_s)->isChecked());
    action(reopened, u"ribbon_tiles"_s)->trigger();
    QCOMPARE(reopenedView->zoomLevel(), tileZoom);
    reopenedView->resetZoomLevel();
}

void RibbonIntegrationTest::detailsLayoutsKeepSeparateSettings()
{
    const QList<QByteArray> kdeRoles{"text", "modificationtime", "type", "size"};
    const QList<QByteArray> explorerRoles{"text", "modificationtime", "type", "size"};
    const QList<int> kdeWidths{350, 190, 180, 85};

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QVERIFY(QDir(directory.path()).mkdir(u"subfolder"_s));
    QFile file(directory.filePath(u"example.txt"_s));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("example");
    file.close();
    const auto url = QUrl::fromLocalFile(directory.path());
    {
        ViewProperties props(url);
        props.setViewMode(WinixExplorerView::DetailsView);
        props.setHeaderColumnWidths(kdeWidths);
        props.setPreviewsShown(true);
    }

    WinixExplorerMainWindow window;
    window.openDirectories({url}, false);
    window.resize(1260, 650);
    window.show();
    auto *view = window.activeViewContainer()->view();
    auto *list = view->findChild<KItemListContainer *>()->controller()->view();
    auto *classic = action(window, u"details"_s);
    auto *explorer = action(window, u"explorer_details"_s);
    QVERIFY(classic && explorer);
    QCOMPARE(classic->text(), u"Details Tree"_s);
    QCOMPARE(explorer->text(), u"Details"_s);
    QTRY_COMPARE(view->itemsCount(), 2);
    QCOMPARE(view->viewMode(), WinixExplorerView::DetailsView);
    QVERIFY(classic->isChecked());
    QCOMPARE(view->visibleRoles(), kdeRoles);
    QVERIFY(list->isHeaderVisible());
    QVERIFY(!list->alternateBackgrounds());
    QVERIFY(list->styleOption().showTreeBranches);
    QCOMPARE(list->header()->columnWidth("text"), 350);
    const auto kdeRowHeight = list->itemRect(0).height();

    explorer->trigger();
    QCOMPARE(view->viewMode(), WinixExplorerView::ExplorerDetailsView);
    QVERIFY(explorer->isChecked());
    QVERIFY(!classic->isChecked());
    QCOMPARE(view->visibleRoles(), explorerRoles);
    QVERIFY(list->isHeaderVisible());
    QVERIFY(!list->alternateBackgrounds());
    QVERIFY(!list->supportsItemExpanding());
    QVERIFY(!list->styleOption().showTreeBranches);
    QCOMPARE(list->styleOption().iconSize, 16);
    QCOMPARE(list->header()->leftPadding(), 13);
    QTRY_COMPARE(list->itemRect(1).top() - list->itemRect(0).bottom(), 10);
    QCOMPARE(list->itemRect(0).height(), kdeRowHeight);
    QVERIFY(list->header()->automaticColumnResizing());

    view->setSortRole("size");
    QCOMPARE(view->sortRole(), QByteArray("size"));
    view->selectAll();
    QCOMPARE(view->selectedItemsCount(), 2);
    view->fitColumnsToContents();
    QVERIFY(!list->header()->automaticColumnResizing());
    const QList<int> explorerWidths = ViewProperties(url).headerColumnWidths();
    QCOMPARE(explorerWidths.size(), explorerRoles.size());

    classic->trigger();
    QCOMPARE(view->viewMode(), WinixExplorerView::DetailsView);
    QCOMPARE(view->visibleRoles(), kdeRoles);
    QCOMPARE(ViewProperties(url).headerColumnWidths(), kdeWidths);
    QVERIFY(!list->alternateBackgrounds());
    QVERIFY(list->styleOption().showTreeBranches);

    explorer->trigger();
    QCOMPARE(ViewProperties(url).headerColumnWidths(), explorerWidths);
    view->setVisibleRoles({"text"});
    const ViewProperties saved(url);
    QCOMPARE(saved.viewMode(), WinixExplorerView::ExplorerDetailsView);
    QCOMPARE(saved.visibleRoles(), QList<QByteArray>{"text"});

    WinixExplorerMainWindow secondWindow;
    secondWindow.openDirectories({url}, false);
    auto *reopened = secondWindow.activeViewContainer()->view();
    QCOMPARE(reopened->viewMode(), WinixExplorerView::ExplorerDetailsView);
    QCOMPARE(reopened->visibleRoles(), QList<QByteArray>{"text"});

    // The display-style action uses a modal dialog.
    QTimer editDialog;
    editDialog.setSingleShot(true);
    bool changedMode = false;
    connect(&editDialog, &QTimer::timeout, &secondWindow, [&] {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (dialog) {
            for (auto *box : dialog->findChildren<QComboBox *>()) {
                const int index = box->findText(u"Details Tree"_s);
                if (index >= 0 && box->currentText() == u"Details"_s) {
                    box->setCurrentIndex(index);
                    changedMode = true;
                    dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
                    return;
                }
            }
            dialog->reject();
        }
    });
    editDialog.start(0);
    action(secondWindow, u"view_properties"_s)->trigger();
    QVERIFY(changedMode);
    QCOMPARE(reopened->viewMode(), WinixExplorerView::DetailsView);
    QCOMPARE(reopened->visibleRoles(), kdeRoles);
    QCOMPARE(ViewProperties(url).headerColumnWidths(), kdeWidths);
}

void RibbonIntegrationTest::detailsNameColumnMoves_data()
{
    QTest::addColumn<Qt::LayoutDirection>("direction");
    QTest::addColumn<int>("mode");
    for (const auto mode : {WinixExplorerView::DetailsView, WinixExplorerView::ExplorerDetailsView}) {
        QTest::newRow(qPrintable(QStringLiteral("%1-ltr").arg(mode))) << Qt::LeftToRight << int(mode);
        QTest::newRow(qPrintable(QStringLiteral("%1-rtl").arg(mode))) << Qt::RightToLeft << int(mode);
    }
}

void RibbonIntegrationTest::detailsNameColumnMoves()
{
    QFETCH(Qt::LayoutDirection, direction);
    QFETCH(int, mode);
    const auto layoutMode = static_cast<WinixExplorerView::Mode>(mode);
    const auto oldDirection = QApplication::layoutDirection();
    const bool oldExpansion = ExplorerDetailsModeSettings::expandableFolders();
    const bool oldTreeExpansion = DetailsModeSettings::expandableFolders();
    const bool oldInline = GeneralSettings::renameInline();
    const bool oldGlobal = GeneralSettings::globalViewProps();
    const auto restore = qScopeGuard([=] {
        QApplication::setLayoutDirection(oldDirection);
        DetailsModeSettings::setExpandableFolders(oldTreeExpansion);
        DetailsModeSettings::self()->save();
        ExplorerDetailsModeSettings::setExpandableFolders(oldExpansion);
        ExplorerDetailsModeSettings::self()->save();
        GeneralSettings::setRenameInline(oldInline);
        GeneralSettings::setGlobalViewProps(oldGlobal);
        GeneralSettings::self()->save();
    });
    QApplication::setLayoutDirection(direction);
    DetailsModeSettings::setExpandableFolders(true);
    DetailsModeSettings::self()->save();
    ExplorerDetailsModeSettings::setExpandableFolders(true);
    ExplorerDetailsModeSettings::self()->save();
    GeneralSettings::setRenameInline(true);
    GeneralSettings::setGlobalViewProps(false);
    GeneralSettings::self()->save();

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QVERIFY(QDir(directory.path()).mkdir(u"folder"_s));
    QFile child(directory.filePath(u"folder/child.txt"_s));
    QVERIFY(child.open(QIODevice::WriteOnly));
    child.close();
    const auto url = QUrl::fromLocalFile(directory.path());
    const QList<QByteArray> order{"type", "text", "modificationtime", "size"};
    {
        ViewProperties props(url);
        props.setViewMode(layoutMode);
        props.setVisibleRoles({"text", "type", "modificationtime", "size"});
        props.setHeaderColumnWidths({260, 135, 180, 95});
        props.save();
    }

    const bool rtl = direction == Qt::RightToLeft;
    {
        WinixExplorerMainWindow window;
        window.openDirectories({url}, false);
        window.resize(1260, 650);
        window.show();
        auto *view = window.activeViewContainer()->view();
        auto *container = view->findChild<KItemListContainer *>();
        auto *list = container->controller()->view();
        auto *graphics = static_cast<QGraphicsView *>(container->viewport());
        view->readSettings();
        QTRY_COMPARE(view->itemsCount(), 1);
        QCOMPARE(view->viewMode(), layoutMode);
        QVERIFY(ExplorerDetailsModeSettings::expandableFolders());
        QVERIFY(list->supportsItemExpanding());

        KItemListHeaderWidget *header = nullptr;
        KItemListWidget *row = nullptr;
        for (auto *item : list->childItems()) {
            if (auto *candidate = dynamic_cast<KItemListHeaderWidget *>(item)) {
                header = candidate;
            }
            if (auto *candidate = dynamic_cast<KItemListWidget *>(item); candidate && candidate->index() == 0) {
                row = candidate;
            }
        }
        QVERIFY(header && row);
        QCOMPARE(header->layoutDirection(), direction);
        const qreal leading = rtl ? header->size().width() - header->rightPadding() : header->leftPadding();
        const auto fromLeading = [=](qreal x) {
            return rtl ? leading - x : leading + x;
        };
        const auto headerPoint = [&](qreal x) {
            return graphics->mapFromScene(header->mapToScene(QPointF(x, header->size().height() / 2)));
        };
        const auto drag = [&](qreal start, qreal end) {
            auto *viewport = graphics->viewport();
            const QPoint from = headerPoint(start);
            const QPoint to = headerPoint(end);
            QTest::mousePress(viewport, Qt::LeftButton, Qt::NoModifier, from);
            QMouseEvent move(QEvent::MouseMove, to, viewport->mapToGlobal(to), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(viewport, &move);
            QTest::mouseRelease(viewport, Qt::LeftButton, Qt::NoModifier, to);
        };

        drag(fromLeading(130), fromLeading(330));
        QCOMPARE(view->visibleRoles(), order);
        QCOMPARE(ViewProperties(url).headerColumnWidths(), (QList<int>{135, 260, 180, 95}));
        QCOMPARE(list->header()->columnWidth("text"), 260);
        QCOMPARE(list->header()->columnWidth("type"), 135);

        QImage image(header->size().toSize(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        {
            QPainter painter(&image);
            header->paint(&painter, nullptr);
        }
        const int left = qRound(rtl ? leading - 670 : leading);
        const int next = left + (rtl ? 95 : 135);
        QCOMPARE(image.pixelColor(left, 2), image.pixelColor(left + 2, 2));
        QVERIFY(image.pixelColor(next, 2) != image.pixelColor(next + 2, 2));

        const qreal nameLeft = rtl ? fromLeading(395) : fromLeading(135);
        const QRectF nameColumn(nameLeft, 0, 260, row->size().height());
        QVERIFY(nameColumn.contains(row->iconRect()));
        QVERIFY(nameColumn.contains(row->textRect()));
        const auto toggle = row->expansionToggleRect();
        QVERIFY(!toggle.isEmpty());
        QVERIFY(nameColumn.contains(toggle));
        QTest::mouseClick(graphics->viewport(), Qt::LeftButton, Qt::NoModifier, graphics->mapFromScene(row->mapToScene(toggle.center())));
        QTRY_VERIFY(list->model()->isExpanded(0));
        QTRY_COMPARE(view->itemsCount(), 2);
        // Select the folder through its label, then invoke inline rename.
        QTest::mouseClick(graphics->viewport(), Qt::LeftButton, Qt::NoModifier, graphics->mapFromScene(row->mapToScene(row->textRect().center())));
        QCOMPARE(view->selectedItemsCount(), 1);
        view->renameSelectedItems();
        QTRY_VERIFY(graphics->findChild<KItemListRoleEditor *>());
        auto *editor = graphics->findChild<KItemListRoleEditor *>();
        QCOMPARE(editor->toPlainText(), u"folder"_s);
        const int editorLeft = graphics->mapFromScene(row->mapToScene(nameColumn.topLeft())).x();
        QVERIFY(editor->geometry().left() >= editorLeft - editor->frameWidth());
        QVERIFY(editor->geometry().right() <= editorLeft + nameColumn.width() + editor->frameWidth());
        QTest::keyClick(editor, Qt::Key_Escape);

        drag(fromLeading(265), fromLeading(60));
        QCOMPARE(view->visibleRoles().first(), QByteArray("text"));
        drag(fromLeading(130), fromLeading(330));
        QCOMPARE(view->visibleRoles(), order);
    }

    WinixExplorerMainWindow reopened;
    reopened.openDirectories({url}, false);
    auto *view = reopened.activeViewContainer()->view();
    auto *list = view->findChild<KItemListContainer *>()->controller()->view();
    QCOMPARE(view->viewMode(), layoutMode);
    QCOMPARE(view->visibleRoles(), order);
    QCOMPARE(list->header()->columnWidth("type"), 135);
    QCOMPARE(list->header()->columnWidth("text"), 260);
    QCOMPARE(list->header()->columnWidth("modificationtime"), 180);
    QCOMPARE(list->header()->columnWidth("size"), 95);

    view->setVisibleRoles({"type", "text", "size"});
    QCOMPARE(ViewProperties(url).headerColumnWidths(), (QList<int>{135, 260, 95}));
    view->setVisibleRoles(order);
    QCOMPARE(ViewProperties(url).headerColumnWidths(), (QList<int>{135, 260, 0, 95}));
}

void RibbonIntegrationTest::compactGeometryAndOverflow_data()
{
    QTest::addColumn<bool>("rtl");
    QTest::newRow("ltr") << false;
    QTest::newRow("rtl") << true;
}

void RibbonIntegrationTest::compactGeometryAndOverflow()
{
    QFETCH(bool, rtl);
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install the Ribbon plugin to exercise command layout.");
    }
    window.setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    window.openDirectories({QUrl::fromLocalFile(directory.path())}, false);
    window.resize(2000, 720);
    window.show();
    QTRY_COMPARE(window.width(), 2000);
    QTest::qWait(100);

    auto *tabs = window.findChild<QTabBar *>(u"ribbonTabs"_s);
    auto *page = window.findChild<QWidget *>(u"ribbonPage"_s);
    auto *row = window.findChild<QToolBar *>(u"ribbonCommandRow"_s);
    QVERIFY(tabs && page && row);
    tabs->setCurrentIndex(3);
    QTest::qWait(100);
    QVERIFY(!row->findChild<QScrollBar *>());
    QTRY_VERIFY(window.findChild<QToolButton *>(u"ribbon_panes"_s));
    const int normalHeight = row->height();
    const auto *extraLargeIcons = window.findChild<QToolButton *>(u"ribbon_icon_size_256"_s);
    const auto *smallIcons = window.findChild<QToolButton *>(u"ribbon_icon_size_16"_s);
    const auto *tiles = window.findChild<QToolButton *>(u"ribbon_tiles"_s);
    QVERIFY(extraLargeIcons && smallIcons && tiles);
    QTRY_VERIFY(extraLargeIcons->isVisible() && smallIcons->isVisible() && tiles->isVisible());
    QTRY_COMPARE(smallIcons->y() - extraLargeIcons->geometry().bottom() - 1, 1);
    QCOMPARE(tiles->y() - smallIcons->geometry().bottom() - 1, 1);
    if (const auto *previewPane = window.findChild<QToolButton *>(u"show_winixpreview_panel"_s)) {
        const auto *detailsPane = window.findChild<QToolButton *>(u"show_information_panel"_s);
        QVERIFY(detailsPane);
        QCOMPARE(detailsPane->y() - previewPane->geometry().bottom() - 1, 2);
    }

    const auto complete = [page] {
        for (auto *control : page->findChildren<QWidget *>()) {
            // Check actual command types, independently of the overflow marker.
            if (!control->isVisible() || !(control->property("ribbonCommand").toBool()
                    || control->property("ribbonNativeControl").toBool() || qobject_cast<QCheckBox *>(control))) {
                continue;
            }
            if (!page->rect().contains(QRect(control->mapTo(page, QPoint()), control->size()))
                    || control->width() < control->minimumSizeHint().width()) {
                return false;
            }
        }
        return true;
    };
    const auto shots = qEnvironmentVariable("WINIXEXPLORER_RIBBON_CAPTURES");
    if (!shots.isEmpty()) {
        QVERIFY(QDir().mkpath(shots));
    }
    for (const int index : {3, 1, 2, 0}) {
        tabs->setCurrentIndex(index);
        window.resize(2000, 720);
        QTRY_COMPARE(window.width(), 2000);
        QTest::qWait(100);
        const int pageHeight = row->height();
        QStringList commands;
        for (auto *control : page->findChildren<QWidget *>()) {
            if (control->property("ribbonCommand").toBool() || qobject_cast<QCheckBox *>(control)) {
                commands.append(control->objectName());
                QTRY_VERIFY2(control->isVisible(), qPrintable(control->objectName()));
            }
        }
        QVERIFY(!commands.isEmpty());
        // Exercise many cuts through icons, labels, galleries and menu arrows,
        // shrinking and then growing again in the same window.
        for (const int width : {1600, 1280, 1000, 760, 530, 531, 539, 547, 563, 601, 641, 719, 767, 997, 1279, 2000}) {
            window.resize(width, 720);
            QTRY_COMPARE(window.width(), width);
            QTest::qWait(50);
            QTRY_VERIFY(complete());
            QCOMPARE(row->height(), pageHeight);
            QVERIFY(!row->findChild<QScrollBar *>());
            if (!shots.isEmpty() && (width == 530 || width == 760 || width == 1000 || width == 1280 || width == 1600)) {
                QVERIFY(window.grab().save(QDir(shots).filePath(
                    QStringLiteral("page-%1-%2-%3.png").arg(index).arg(QString::fromLatin1(QTest::currentDataTag())).arg(width))));
            }
        }
        for (const auto &name : commands) {
            // The host may rebuild the page when asynchronous action state or
            // location context arrives; inspect the current command instance.
            QTRY_VERIFY2(page->findChild<QWidget *>(name) && page->findChild<QWidget *>(name)->isVisible(), qPrintable(name));
        }
    }
    tabs->setCurrentIndex(3);
    window.resize(760, 620);
    QTest::qWait(50);
    auto *options = window.findChild<QToolButton *>(u"options_configure"_s);
    QVERIFY(options && options->isHidden());
    auto *panes = window.findChild<QToolButton *>(u"ribbon_panes"_s);
    QVERIFY(panes && panes->isVisible());
    const auto before = panes->mapTo(page, QPoint());
    QWheelEvent wheel(QPointF(page->rect().center()), page->mapToGlobal(page->rect().center()),
                      QPoint(), QPoint(-120, 0), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(page, &wheel);
    options->setFocus();
    QTest::qWait(20);
    QVERIFY(!options->hasFocus());
    QCOMPARE(panes->mapTo(page, QPoint()), before);
    window.resize(2000, 720);
    QTRY_VERIFY(options->isVisible());
    QCOMPARE(row->height(), normalHeight);

    auto largerFont = window.font();
    largerFont.setPointSize(largerFont.pointSize() + 6);
    window.setFont(largerFont);
    QTRY_VERIFY(row->height() > normalHeight);
    for (const int index : {3, 1, 2, 0}) {
        tabs->setCurrentIndex(index);
        window.resize(760, 720);
        QTest::qWait(50);
        QTRY_VERIFY(complete());
        QVERIFY(page->height() >= page->minimumSizeHint().height());
    }
}

void RibbonIntegrationTest::homeAndContext()
{
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install the Ribbon plugin to exercise Home and contextual tabs.");
    }
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QFile image(directory.filePath(u"sample.png"_s));
    QVERIFY(image.open(QIODevice::WriteOnly));
    image.close();
    window.openDirectories({QUrl::fromLocalFile(directory.path())}, false);
    window.resize(1260, 650);
    window.show();

    auto *tabs = window.findChild<QTabBar *>(u"ribbonTabs"_s);
    QTRY_VERIFY(window.findChild<QToolButton *>(u"details"_s));
    tabs->setCurrentIndex(1);
    auto *selectAll = window.findChild<QToolButton *>(u"edit_select_all"_s);
    QVERIFY(selectAll);
    auto *view = window.activeViewContainer()->view();
    QTRY_VERIFY(!action(window, u"stop"_s)->isEnabled());
    selectAll->click();
    QTRY_COMPARE(view->selectedItemsCount(), 1);
    QTRY_COMPARE(tabs->count(), 4);
    auto *copyPath = window.findChild<QToolButton *>(u"copy_location"_s);
    QVERIFY(copyPath);
    copyPath->click();
    QCOMPARE(QApplication::clipboard()->text(), image.fileName());

    auto *selectNone = window.findChild<QToolButton *>(u"ribbon_select_none"_s);
    QTRY_VERIFY(selectNone && selectNone->isEnabled());
    selectNone->click();
    QTRY_COMPARE(view->selectedItemsCount(), 0);
    QTRY_COMPARE(tabs->count(), 4);

    tabs->setCurrentIndex(0);
    auto *newTab = window.findChild<QToolButton *>(u"new_tab"_s);
    QVERIFY(newTab && newTab->isEnabled());
    auto *tabWidget = window.findChild<QTabWidget *>(u"tabWidget"_s);
    QVERIFY(tabWidget);
    const int before = tabWidget->count();
    newTab->click();
    QTRY_COMPARE(tabWidget->count(), before + 1);
}

void RibbonIntegrationTest::shareCommands()
{
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install the Ribbon plugin to exercise Share commands.");
    }
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto name = u"Sample #100% العربية.txt"_s;
    QFile text(directory.filePath(name));
    QVERIFY(text.open(QIODevice::WriteOnly));
    QVERIFY(text.write("Share and compression fixture\n") > 0);
    text.close();
    QFile binary(directory.filePath(u"binary.bin"_s));
    QVERIFY(binary.open(QIODevice::WriteOnly));
    QCOMPARE(binary.write(QByteArray(1024, '\0')), 1024);
    binary.close();
    QImage image(8, 8, QImage::Format_RGB32);
    image.fill(Qt::blue);
    QVERIFY(image.save(directory.filePath(u"image.png"_s)));
    QVERIFY(QDir(directory.path()).mkdir(u"Folder"_s));
    QVERIFY(QDir(directory.path()).mkdir(u"Other Folder"_s));

    window.openDirectories({QUrl::fromLocalFile(directory.path())}, false);
    window.resize(1260, 650);
    window.show();
    auto *tabs = window.findChild<QTabBar *>(u"ribbonTabs"_s);
    QVERIFY(tabs);
    tabs->setCurrentIndex(2);
    QTRY_VERIFY(!action(window, u"stop"_s)->isEnabled());
    auto *toolbar = window.guiFactory()->container(u"ribbonShare"_s, &window);
    QVERIFY(toolbar);
    QStringList commands;
    for (const auto *entry : toolbar->actions()) {
        commands.append(entry->objectName());
    }
    QCOMPARE(commands, (QStringList{u"ribbon_share"_s, u"ribbon_email"_s, u"ribbon_compress"_s,
                                    u"ribbon_specific_people"_s, u"ribbon_advanced_security"_s}));
    for (const auto *id : {"ribbon_print", "ribbon_burn", "ribbon_fax", "ribbon_remove_access"}) {
        QVERIFY(!action(window, QString::fromLatin1(id)));
    }
    auto *compress = action(window, u"ribbon_compress"_s);
    auto *folder = action(window, u"ribbon_specific_people"_s);
    auto *permissions = action(window, u"ribbon_advanced_security"_s);
    auto *share = action(window, u"ribbon_share"_s);
    auto *email = action(window, u"ribbon_email"_s);
    QVERIFY(compress && folder && permissions && share && email);
    const bool sharingAvailable = KPluginMetaData::findPluginById(u"kf6/kfileitemaction"_s, u"sharefileitemaction"_s).isValid();
    const bool emailAvailable = sharingAvailable && KPluginMetaData::findPluginById(u"kf6/purpose"_s, u"emailplugin"_s).isValid();
    QCOMPARE(folder->text(), u"Share folder"_s);
    QCOMPARE(permissions->text(), u"Permissions"_s);
    QCOMPARE(compress->text(), u"Compress"_s);
    QVERIFY(!compress->isEnabled());
    QVERIFY(!folder->isEnabled());
    QVERIFY(!permissions->isEnabled());
    QVERIFY(!share->isEnabled());
    QVERIFY(!email->isEnabled());

    auto *view = window.activeViewContainer()->view();
    view->selectItems(QRegularExpression(u"^"_s + QRegularExpression::escape(name) + u"$"_s), true);
    QTRY_VERIFY(compress->isEnabled());
    QTRY_VERIFY(permissions->isEnabled());
    QTRY_COMPARE(share->isEnabled(), sharingAvailable);
    QTRY_COMPARE(email->isEnabled(), emailAvailable);
    QVERIFY(!folder->isEnabled());
    compress->trigger();
    QFile arguments(QDir(qEnvironmentVariable("XDG_STATE_HOME")).filePath(u"ribbon-compress-arguments.txt"_s));
    QTRY_VERIFY(arguments.exists() && arguments.size() > 0);
    QVERIFY(arguments.open(QIODevice::ReadOnly));
    const QByteArray prefix = directory.path().toUtf8() + "\n--add\n--dialog\n--changetofirstpath\n--\n";
    QCOMPARE(arguments.readAll(), prefix + text.fileName().toUtf8() + '\n');
    arguments.close();
    view->clearSelection();
    view->selectItems(QRegularExpression(u"^image\\.png$"_s), true);
    QTRY_VERIFY(compress->isEnabled());
    view->selectItems(QRegularExpression(u"\\.txt$"_s), true);
    QTRY_COMPARE(view->selectedItemsCount(), 2);
    QTRY_VERIFY(compress->isEnabled());
    QVERIFY(arguments.remove());
    compress->trigger();
    QTRY_VERIFY(arguments.exists() && arguments.size() > 0);
    QVERIFY(arguments.open(QIODevice::ReadOnly));
    const auto multipleArguments = arguments.readAll();
    QVERIFY(multipleArguments.startsWith(prefix));
    auto paths = QString::fromUtf8(multipleArguments.mid(prefix.size())).split(u'\n', Qt::SkipEmptyParts);
    paths.sort();
    QStringList expectedPaths{text.fileName(), directory.filePath(u"image.png"_s)};
    expectedPaths.sort();
    QCOMPARE(paths, expectedPaths);
    arguments.close();
    QVERIFY(permissions->isEnabled());
    QTRY_COMPARE(share->isEnabled(), sharingAvailable);
    QTRY_COMPARE(email->isEnabled(), emailAvailable);
    view->clearSelection();
    view->selectItems(QRegularExpression(u"^binary\\.bin$"_s), true);
    QTRY_COMPARE(view->selectedItemsCount(), 1);
    QTRY_VERIFY(compress->isEnabled());
    view->clearSelection();
    view->selectItems(QRegularExpression(u"^Folder$"_s), true);
    QTRY_COMPARE(view->selectedItemsCount(), 1);
    const bool samba = KPluginMetaData::findPluginById(u"kf6/propertiesdialog"_s, u"sambausershareplugin"_s).isValid();
    QTRY_COMPARE(folder->isEnabled(), samba);
    QTRY_VERIFY(compress->isEnabled());
    QVERIFY(arguments.remove());
    compress->trigger();
    QTRY_VERIFY(arguments.exists() && arguments.size() > 0);
    QVERIFY(arguments.open(QIODevice::ReadOnly));
    QCOMPARE(arguments.readAll(), prefix + directory.filePath(u"Folder"_s).toUtf8() + '\n');
    arguments.close();
    QTRY_VERIFY(!share->isEnabled());
    QTRY_VERIFY(!email->isEnabled());
    view->selectItems(QRegularExpression(u"\\.txt$"_s), true);
    QTRY_COMPARE(view->selectedItemsCount(), 2); // A folder and a file.
    QTRY_VERIFY(compress->isEnabled());
    QTRY_VERIFY(!share->isEnabled());
    QTRY_VERIFY(!email->isEnabled());
    view->selectItems(QRegularExpression(u"^Other Folder$"_s), true);
    QTRY_COMPARE(view->selectedItemsCount(), 3); // Multiple folders and a file.
    QTRY_VERIFY(!share->isEnabled());
    QTRY_VERIFY(!email->isEnabled());
    view->selectItems(QRegularExpression(u"\\.txt$"_s), false);
    QTRY_COMPARE(view->selectedItemsCount(), 2); // Folders only.
    QTRY_VERIFY(!share->isEnabled());
    QTRY_VERIFY(!email->isEnabled());
    view->clearSelection();
    view->selectItems(QRegularExpression(u"\\.(txt|png)$"_s), true);
    QTRY_COMPARE(view->selectedItemsCount(), 2); // Re-enable after folder/mixed selections.
    QTRY_COMPARE(share->isEnabled(), sharingAvailable);
    QTRY_COMPARE(email->isEnabled(), emailAvailable);
    view->clearSelection();
    QTRY_VERIFY(!compress->isEnabled());
    QTRY_VERIFY(!permissions->isEnabled());
    QVERIFY(!folder->isEnabled());
    QTRY_VERIFY(!share->isEnabled());
    QTRY_VERIFY(!email->isEnabled());
}

void RibbonIntegrationTest::shareAccessDialogs()
{
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install the Ribbon plugin to exercise access dialogs.");
    }
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QFile file(directory.filePath(u"permissions.txt"_s));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("Permissions fixture\n");
    file.close();
    QVERIFY(file.setPermissions(QFile::ReadOwner | QFile::WriteOwner));
    QVERIFY(QDir(directory.path()).mkdir(u"Folder"_s));
    window.openDirectories({QUrl::fromLocalFile(directory.path())}, false);
    window.show();
    QTRY_VERIFY(!action(window, u"stop"_s)->isEnabled());
    auto *view = window.activeViewContainer()->view();
    view->selectItems(QRegularExpression(u"\\.txt$"_s), true);
    auto *permissions = action(window, u"ribbon_advanced_security"_s);
    QTRY_VERIFY(permissions->isEnabled());
    permissions->trigger();
    QTRY_VERIFY(window.findChild<KPropertiesDialog *>());
    QPointer<KPropertiesDialog> dialog = window.findChild<KPropertiesDialog *>();
    QVERIFY(dialog->isVisible());
    QCOMPARE(dialog->currentPage()->name(), i18nd("kio6", "&Permissions"));
    QCOMPARE(dialog->items().first().url(), QUrl::fromLocalFile(file.fileName()));
    QVERIFY(!QFileInfo(file).permissions().testFlag(QFile::ReadOther));
    const auto controls = dialog->currentPage()->widget()->findChildren<QComboBox *>();
    QVERIFY(controls.size() >= 3);
    // The native Permissions page orders these as owner, group, others.
    auto *others = controls.at(2);
    QCOMPARE(others->currentIndex(), 0); // Forbidden
    others->setCurrentIndex(1); // Can Only Read
    Q_EMIT others->activated(1);
    dialog->accept();
    QTRY_VERIFY(dialog.isNull());
    QTRY_VERIFY(QFileInfo(file).permissions().testFlag(QFile::ReadOther));

    view->selectItems(QRegularExpression(u"^Folder$"_s), true);
    QTRY_COMPARE(view->selectedItemsCount(), 2);
    permissions->trigger();
    QTRY_VERIFY(window.findChild<KPropertiesDialog *>());
    dialog = window.findChild<KPropertiesDialog *>();
    QCOMPARE(dialog->currentPage()->name(), i18nd("kio6", "&Permissions"));
    QCOMPARE(dialog->items().size(), 2);
    dialog->reject();
    QTRY_VERIFY(dialog.isNull());

    view->clearSelection();
    view->selectItems(QRegularExpression(u"^Folder$"_s), true);
    QTRY_COMPARE(view->selectedItemsCount(), 1);
    auto *folder = action(window, u"ribbon_specific_people"_s);
    if (KPluginMetaData::findPluginById(u"kf6/propertiesdialog"_s, u"sambausershareplugin"_s).isValid()) {
        QTRY_VERIFY(folder->isEnabled());
        folder->trigger();
        QTRY_VERIFY(window.findChild<KPropertiesDialog *>());
        dialog = window.findChild<KPropertiesDialog *>();
        QVERIFY(dialog->isVisible());
        QCOMPARE(dialog->currentPage()->name(), i18ndc("kio6", "@title:tab", "Share"));
        QCOMPARE(dialog->items().first().url(), QUrl::fromLocalFile(directory.filePath(u"Folder"_s)));
        dialog->reject(); // Inspect the real Samba page without creating a network share.
        QTRY_VERIFY(dialog.isNull());
    } else {
        QVERIFY(!folder->isEnabled());
    }
}

void RibbonIntegrationTest::pasteShortcut()
{
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install the Ribbon plugin to exercise Paste shortcut.");
    }

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QDir root(directory.path());
    QVERIFY(root.mkpath(u"source/Folder #100%"_s));
    QVERIFY(root.mkdir(u"destination"_s));
    QVERIFY(root.mkdir(u"read-only"_s));
    const QString readOnly = root.filePath(u"read-only"_s);
    QVERIFY(QFile::setPermissions(readOnly, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
    const auto source = QUrl::fromLocalFile(root.filePath(u"source"_s));
    const auto destination = QUrl::fromLocalFile(root.filePath(u"destination"_s));
    const auto folder = QUrl::fromLocalFile(root.filePath(u"source/Folder #100%"_s));
    const QString fileName = u"file $USER.txt"_s;
    QFile file(root.filePath(u"source/"_s + fileName));
    QVERIFY(file.open(QIODevice::WriteOnly));
    const QByteArray content("Paste shortcut fixture\n");
    QCOMPARE(file.write(content), content.size());
    file.close();

    auto *clipboard = QApplication::clipboard();
    const auto clearClipboard = qScopeGuard([clipboard] { clipboard->clear(); });
    window.openDirectories({source}, false);
    window.resize(1260, 650);
    window.show();
    clipboard->setText(file.fileName());
    window.findChild<QTabBar *>(u"ribbonTabs"_s)->setCurrentIndex(1);
    auto *paste = action(window, u"ribbon_paste_shortcut"_s);
    auto *copy = action(window, u"edit_copy"_s);
    QVERIFY(paste && copy);
    const auto click = [&window](const QAction *command) {
        auto *button = window.findChild<QToolButton *>(command->objectName());
        if (!button || !button->isEnabled()) {
            return false;
        }
        QTest::mouseClick(button, Qt::LeftButton);
        return true;
    };
    QTRY_VERIFY(!paste->isEnabled());
    auto *container = window.activeViewContainer();
    auto *view = container->view();
    QTRY_COMPARE(view->itemsCount(), 2);
    view->selectAll();
    QTRY_VERIFY(copy->isEnabled());
    action(window, u"edit_cut"_s)->trigger();
    QVERIFY(clipboard->mimeData()->hasUrls());
    QCoreApplication::processEvents();
    QVERIFY(!paste->isEnabled());
    QVERIFY(click(copy));
    QTRY_VERIFY(paste->isEnabled());

    if (!QFileInfo(readOnly).isWritable()) {
        container->setUrl(QUrl::fromLocalFile(readOnly));
        QTRY_VERIFY(!paste->isEnabled());
    }
    container->setUrl(destination);
    QTRY_VERIFY(paste->isEnabled());
    const QDir output(destination.toLocalFile());
    const QList<QUrl> targets{QUrl::fromLocalFile(file.fileName()), folder};
    for (int attempt = 1; attempt <= 3; ++attempt) {
        QVERIFY(click(paste));
        for (const auto &target : targets) {
            QString name = target.fileName() + u" - Shortcut"_s;
            if (attempt > 1) {
                name += u" (%1)"_s.arg(attempt);
            }
            const QFileInfo entry(output.filePath(name + u".desktop"));
            QVERIFY(entry.isFile() && !entry.isSymLink());
            const KDesktopFile shortcut(entry.filePath());
            QVERIFY(shortcut.hasLinkType());
            QCOMPARE(shortcut.readName(), name);
            QCOMPARE(QUrl(shortcut.readUrl()), target);
        }
    }
    QVERIFY(paste->isEnabled());
    QCOMPARE(output.entryList(QDir::Files).size(), 6);

    const auto activate = [view](const QString &name) {
        view->clearSelection();
        view->selectItems(QRegularExpression(u"^"_s + QRegularExpression::escape(name) + u"(\\.desktop)?$"_s), true);
        if (view->selectedItemsCount() != 1) {
            return false;
        }
        view->activateSelection();
        return true;
    };
    QTRY_COMPARE(view->itemsCount(), 6);
    QVERIFY(activate(fileName + u" - Shortcut"_s));
    QFile opened(QDir(qEnvironmentVariable("XDG_STATE_HOME")).filePath(u"shortcut-target-opened.txt"_s));
    QTRY_VERIFY(opened.exists());
    QVERIFY(opened.open(QIODevice::ReadOnly));
    QCOMPARE(opened.readAll(), content);
    QCOMPARE(container->url(), destination);

    QVERIFY(activate(u"Folder #100% - Shortcut"_s));
    QTRY_VERIFY(container->url().matches(folder, QUrl::StripTrailingSlash));
    clipboard->clear();
    QTRY_VERIFY(!paste->isEnabled());
}

void RibbonIntegrationTest::openWithListsApplicationsInOneMenu()
{
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install the Ribbon plugin to exercise Open With.");
    }

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QFile file(directory.filePath(u"sample.txt"_s));
    QVERIFY(file.open(QIODevice::WriteOnly));
    const QByteArray content("Open With fixture\n");
    QCOMPARE(file.write(content), content.size());
    file.close();

    window.openDirectories({QUrl::fromLocalFile(directory.path())}, false);
    window.resize(1260, 650);
    window.show();
    auto *tabs = window.findChild<QTabBar *>(u"ribbonTabs"_s);
    QVERIFY(tabs);
    QTRY_VERIFY(window.findChild<QToolButton *>(u"details"_s));
    tabs->setCurrentIndex(1);
    QTRY_VERIFY(!action(window, u"stop"_s)->isEnabled());
    action(window, u"edit_select_all"_s)->trigger();
    QTRY_COMPARE(window.activeViewContainer()->view()->selectedItemsCount(), 1);

    QTRY_VERIFY(window.findChild<QToolButton *>(u"ribbon_open_with"_s));
    auto *button = window.findChild<QToolButton *>(u"ribbon_open_with"_s);
    QTRY_VERIFY(button->isEnabled());
    QVERIFY(button->menu());
    auto *menu = button->menu();
    const auto position = button->mapToGlobal(button->rect().bottomLeft());
    menu->popup(position);
    QVERIFY(menu->isVisible());
    const auto entryCount = menu->actions().size();
    QVERIFY(entryCount >= 3);
    QVERIFY(menu->actions().first()->text().contains(u"Ribbon Test Preferred"));
    for (const auto *entry : menu->actions()) {
        QVERIFY(!entry->menu());
    }
    menu->close();

    menu->popup(position);
    QCOMPARE(menu->actions().size(), entryCount);
    QVERIFY(menu->actions().first()->text().contains(u"Ribbon Test Preferred"));
    QAction *alternative = nullptr;
    bool hasApplicationChooser = false;
    for (auto *entry : menu->actions().mid(1)) {
        if (entry->text() == u"Ribbon Test Alternative") {
            alternative = entry;
        }
        hasApplicationChooser |= entry->text().contains(u"Other Application");
    }
    QVERIFY(alternative);
    QVERIFY(hasApplicationChooser);
    QSignalSpy triggered(alternative, &QAction::triggered);
    menu->setActiveAction(alternative);
    QTest::keyClick(menu, Qt::Key_Return);
    QCOMPARE(triggered.size(), 1);

    QFile opened(QDir(qEnvironmentVariable("XDG_STATE_HOME")).filePath(u"ribbon-opened.txt"_s));
    QTRY_VERIFY(opened.exists());
    QVERIFY(opened.open(QIODevice::ReadOnly));
    QCOMPARE(opened.readAll(), content);
}

static QDialog *toolbarEditor(WinixExplorerMainWindow &window)
{
    if (auto *ribbon = window.findChild<QDialog *>(u"ribbonCustomization"_s)) {
        return ribbon;
    }
    return window.findChild<KEditToolBar *>();
}

static QDialogButtonBox *editorButtons(QDialog &editor)
{
    if (auto *buttons = editor.findChild<QDialogButtonBox *>(u"ribbonCustomizationButtons"_s)) {
        return buttons;
    }
    return editor.findChild<QDialogButtonBox *>();
}

void RibbonIntegrationTest::configureToolbarsPersistsChanges()
{
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install the Ribbon plugin to exercise toolbar customization.");
    }
    window.openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
    window.resize(1260, 650);
    window.show();
    auto *configure = action(window, u"options_configure_toolbars"_s);
    QVERIFY(configure);
    configure->trigger();
    QTRY_VERIFY(toolbarEditor(window));
    QPointer<QDialog> editor = toolbarEditor(window);
    QVERIFY(editor->isVisible());
    auto *chooser = editor->findChild<QComboBox *>();
    QVERIFY(chooser);
    int index = -1;
    for (int i = 0; i < chooser->count(); ++i) {
        if (chooser->itemText(i).startsWith(u"Ribbon – View")) {
            index = i;
            break;
        }
    }
    QVERIFY(index >= 0);
    chooser->setCurrentIndex(index);
    Q_EMIT chooser->activated(index);
    const auto *filter = action(window, u"toggle_filter"_s);
    QVERIFY(filter);
    auto *available = findListWith(*editor, filter->text());
    QVERIFY(available);
    auto *item = available->findItems(filter->text(), Qt::MatchExactly).first();
    available->setCurrentItem(item);
    Q_EMIT available->itemDoubleClicked(item);

    auto *buttons = editorButtons(*editor);
    QVERIFY(buttons);
    QVERIFY(buttons->button(QDialogButtonBox::Apply)->isEnabled());
    buttons->button(QDialogButtonBox::Apply)->click();
    auto *model = window.guiFactory()->container(u"ribbonView"_s, &window);
    QVERIFY(model && model->actions().contains(filter));
    QVERIFY(window.activeViewContainer()->urlNavigator());
    QTRY_VERIFY(window.findChild<QToolButton *>(u"toggle_filter"_s));
    editor->close();
    QTRY_VERIFY(editor.isNull());

    WinixExplorerMainWindow nextWindow;
    auto *reopened = nextWindow.guiFactory()->container(u"ribbonView"_s, &nextWindow);
    QVERIFY(reopened);
    QVERIFY(reopened->actions().contains(action(nextWindow, u"toggle_filter"_s)));

    configure->trigger();
    QTRY_VERIFY(toolbarEditor(window));
    editor = toolbarEditor(window);
    chooser = editor->findChild<QComboBox *>();
    chooser->setCurrentIndex(index);
    Q_EMIT chooser->activated(index);
    auto *active = findListWith(*editor, filter->iconText());
    QVERIFY(active);
    item = active->findItems(filter->iconText(), Qt::MatchExactly).first();
    active->setCurrentItem(item);
    Q_EMIT active->itemDoubleClicked(item);
    buttons = editorButtons(*editor);
    QVERIFY(buttons->button(QDialogButtonBox::Apply)->isEnabled());
    buttons->button(QDialogButtonBox::Apply)->click();
    model = window.guiFactory()->container(u"ribbonView"_s, &window);
    QVERIFY(model && !model->actions().contains(filter));
    QTRY_VERIFY(!window.findChild<QToolButton *>(u"toggle_filter"_s));
    if (editor) {
        editor->close();
    }
}

static void captureCustomization(QWidget &widget, const QString &filename)
{
    const auto directory = qEnvironmentVariable("WINIXEXPLORER_RIBBON_CUSTOMIZATION_SHOTS");
    if (!directory.isEmpty()) {
        QDir().mkpath(directory);
        QTest::qWait(60);
        widget.grab().save(directory + QLatin1Char('/') + filename);
    }
}

static int ribbonTab(QTabBar &tabs, const QString &id)
{
    for (int i = 0; i < tabs.count(); ++i) {
        if (tabs.tabData(i) == id) {
            return i;
        }
    }
    return -1;
}

static bool selectToolbar(QDialog &editor, const QString &title)
{
    auto *chooser = editor.findChild<QComboBox *>();
    if (!chooser) {
        return false;
    }
    for (int i = 0; i < chooser->count(); ++i) {
        if (chooser->itemText(i).startsWith(title)) {
            chooser->setCurrentIndex(i);
            Q_EMIT chooser->activated(i);
            return true;
        }
    }
    return false;
}

static bool moveEditorAction(QDialog &editor, const QString &label)
{
    auto *list = findListWith(editor, label);
    if (!list) {
        return false;
    }
    auto *item = list->findItems(label, Qt::MatchExactly).first();
    list->setCurrentItem(item);
    Q_EMIT list->itemDoubleClicked(item);
    return true;
}

static const QStringList deferredContextTitles{
    u"Network"_s, u"Recycle Bin Tools"_s, u"Drive Tools"_s, u"Picture Tools"_s,
    u"Music Tools"_s, u"Video Tools"_s, u"Compressed Folder Tools"_s, u"Disc Image Tools"_s,
    u"Shortcut Tools"_s, u"Application Tools"_s, u"Library Tools"_s, u"HomeGroup"_s,
};

void RibbonIntegrationTest::contextualTabsCustomization()
{
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install Ribbon to exercise contextual tab customization.");
    }
    QTemporaryDir files;
    QVERIFY(files.isValid());
    QFile picture(files.filePath(u"picture.png"_s));
    QVERIFY(picture.open(QIODevice::WriteOnly));
    picture.write(QByteArray::fromHex("89504e470d0a1a0a"));
    picture.close();
    window.openDirectories({QUrl::fromLocalFile(files.path())}, false);
    window.resize(1260, 650);
    window.show();
    auto *tabs = window.findChild<QTabBar *>(u"ribbonTabs"_s);
    QVERIFY(tabs);
    QVERIFY(ribbonTab(*tabs, u"picture"_s) < 0);
    action(window, u"options_configure_toolbars"_s)->trigger();
    QTRY_VERIFY(toolbarEditor(window));
    QPointer<QDialog> editor = toolbarEditor(window);
    for (const auto &title : {u"Computer"_s, u"Search Tools"_s}) {
        QVERIFY2(selectToolbar(*editor, u"Ribbon – "_s + title), qPrintable(title));
    }
    for (const auto &title : deferredContextTitles) {
        QVERIFY2(!selectToolbar(*editor, u"Ribbon – "_s + title), qPrintable(title));
    }
    captureCustomization(*editor, u"contextual-editor.png"_s);
    editor->close();
    QTRY_VERIFY(editor.isNull());
    auto *view = window.activeViewContainer()->view();
    QTRY_COMPARE(view->itemsCount(), 1);
    view->selectAll();
    QTRY_COMPARE(view->selectedItemsCount(), 1);
    QCOMPARE(tabs->count(), 4);
    QVERIFY(ribbonTab(*tabs, u"picture"_s) < 0);
    view->clearSelection();
    auto *filter = action(window, u"toggle_filter"_s);

    // Search keeps the native filter/scope widget next to ordinary added tools.
    action(window, u"options_configure_toolbars"_s)->trigger();
    QTRY_VERIFY(toolbarEditor(window));
    editor = toolbarEditor(window);
    QVERIFY(selectToolbar(*editor, u"Ribbon – Search Tools"_s));
    QVERIFY(moveEditorAction(*editor, filter->text()));
    editorButtons(*editor)->button(QDialogButtonBox::Ok)->click();
    QTRY_VERIFY(editor.isNull());
    action(window, u"edit_find"_s)->trigger();
    QTRY_VERIFY(ribbonTab(*tabs, u"search"_s) >= 0);
    tabs->setCurrentIndex(ribbonTab(*tabs, u"search"_s));
    auto *native = window.activeViewContainer()->searchTools();
    QVERIFY(native && native->defaultWidget());
    QTRY_VERIFY(native->defaultWidget()->isVisible());
    QTRY_VERIFY(window.findChild<QToolButton *>(u"toggle_filter"_s));
    tabs->setCurrentIndex(3);
    tabs->setCurrentIndex(ribbonTab(*tabs, u"search"_s));
    QTRY_VERIFY(native->defaultWidget()->isVisible());

    // Restore the added tools so other cases share only the installed defaults.
    action(window, u"options_configure_toolbars"_s)->trigger();
    QTRY_VERIFY(toolbarEditor(window));
    editor = toolbarEditor(window);
    for (const auto &title : deferredContextTitles) {
        QVERIFY2(!selectToolbar(*editor, u"Ribbon – "_s + title), qPrintable(title));
    }
    QVERIFY(selectToolbar(*editor, u"Ribbon – Search Tools"_s));
    QVERIFY(moveEditorAction(*editor, filter->iconText()));
    editorButtons(*editor)->button(QDialogButtonBox::Ok)->click();
    QTRY_VERIFY(editor.isNull());
}

void RibbonIntegrationTest::customizationParentCanDisappear()
{
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install Ribbon to exercise dialog lifetime.");
    }
    window.openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
    window.show();
    action(window, u"options_configure_toolbars"_s)->trigger();
    QTRY_VERIFY(toolbarEditor(window));
    QPointer<QDialog> editor = toolbarEditor(window);
    auto *add = editor->findChild<QPushButton *>(u"ribbonAddTab"_s);
    QVERIFY(add);
    bool opened = false;
    QTimer::singleShot(0, qApp, [&] {
        opened = editor->findChild<QInputDialog *>(u"ribbonTabNameDialog"_s) != nullptr;
        delete editor.data();
    });
    add->click();
    QVERIFY(opened);
    QVERIFY(editor.isNull());
}

void RibbonIntegrationTest::customRibbonTabs()
{
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install Ribbon to exercise custom tabs.");
    }
    window.openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
    window.resize(1260, 650);
    window.show();
    auto *tabs = window.findChild<QTabBar *>(u"ribbonTabs"_s);
    QVERIFY(tabs);
    const auto name = QString::fromUtf8("أدواتي & <Tools>");
    auto displayedName = name;
    displayedName.replace(QLatin1Char('&'), u"&&"_s);
    if (qEnvironmentVariableIsSet("WINIXEXPLORER_CUSTOM_TAB_RESTART")) {
        int custom = -1;
        for (int i = 0; i < tabs->count(); ++i) {
            if (tabs->tabText(i) == displayedName) {
                custom = i;
                break;
            }
        }
        QVERIFY(custom >= 0);
        const auto id = tabs->tabData(custom).toString();
        QVERIFY(id.startsWith(u"ribbonCustom_"));
        auto *model = window.guiFactory()->container(id, &window);
        QVERIFY(model && model->actions().contains(action(window, u"toggle_filter"_s)));
        tabs->setCurrentIndex(custom);
        QTRY_VERIFY(window.findChild<QToolButton *>(u"toggle_filter"_s));
        QVERIFY(window.activeViewContainer()->urlNavigator());
        return;
    }
    auto createTab = [&name](QDialog &editor, bool cancelName = false) {
        auto *add = editor.findChild<QPushButton *>(u"ribbonAddTab"_s);
        if (!add) {
            return false;
        }
        bool named = false;
        QTimer::singleShot(0, &editor, [&editor, &name, cancelName, &named] {
            if (auto *dialog = editor.findChild<QInputDialog *>(u"ribbonTabNameDialog"_s)) {
                dialog->setTextValue(name);
                named = true;
                if (cancelName) {
                    dialog->reject();
                } else {
                    dialog->accept();
                }
            }
        });
        add->click();
        return named;
    };
    const int initialCount = tabs->count();
    action(window, u"options_configure_toolbars"_s)->trigger();
    QTRY_VERIFY(toolbarEditor(window));
    QPointer<QDialog> editor = toolbarEditor(window);
    QCOMPARE(editor->objectName(), u"ribbonCustomization"_s);
    auto *chooser = editor->findChild<QComboBox *>();
    const int initialChoices = chooser->count();
    QVERIFY(createTab(*editor, true));
    QCOMPARE(chooser->count(), initialChoices);
    // Pending edits survive the editor rebuild when adding a tab.
    QVERIFY(selectToolbar(*editor, u"Ribbon – View"_s));
    auto *filter = action(window, u"toggle_filter"_s);
    QVERIFY(moveEditorAction(*editor, filter->text()));
    QVERIFY(createTab(*editor));
    QCOMPARE(editor->findChild<QComboBox *>()->count(), initialChoices + 1);
    QVERIFY(selectToolbar(*editor, u"Ribbon – "_s + name));
    QVERIFY(moveEditorAction(*editor, filter->text()));
    QCOMPARE(tabs->count(), initialCount);
    QTest::keyClick(editor->findChild<KEditToolBar *>(), Qt::Key_Escape);
    QTRY_VERIFY(editor.isNull());
    QCOMPARE(tabs->count(), initialCount);
    auto *viewModel = window.guiFactory()->container(u"ribbonView"_s, &window);
    QVERIFY(viewModel && !viewModel->actions().contains(filter));

    // Apply updates another already-open window and persists to a new one.
    WinixExplorerMainWindow other;
    other.openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
    other.show();
    action(window, u"options_configure_toolbars"_s)->trigger();
    QTRY_VERIFY(toolbarEditor(window));
    editor = toolbarEditor(window);
    QVERIFY(createTab(*editor));
    QVERIFY(selectToolbar(*editor, u"Ribbon – "_s + name));
    QVERIFY(moveEditorAction(*editor, filter->text()));
    captureCustomization(*editor, u"custom-editor.png"_s);
    editorButtons(*editor)->button(QDialogButtonBox::Apply)->click();
    QTRY_COMPARE(tabs->count(), initialCount + 1);
    const auto id = tabs->tabData(4).toString();
    QVERIFY(id.startsWith(u"ribbonCustom_"));
    QCOMPARE(tabs->tabText(4), displayedName);
    auto *otherTabs = other.findChild<QTabBar *>(u"ribbonTabs"_s);
    QTRY_VERIFY(ribbonTab(*otherTabs, id) >= 0);
    tabs->setCurrentIndex(ribbonTab(*tabs, id));
    QTRY_VERIFY(window.findChild<QToolButton *>(u"toggle_filter"_s));
    captureCustomization(window, u"custom-tab.png"_s);
    QSignalSpy triggered(filter, &QAction::triggered);
    window.findChild<QToolButton *>(u"toggle_filter"_s)->click();
    QCOMPARE(triggered.count(), 1);
    // Cancel after Apply retains what was applied, including the custom tab.
    editorButtons(*editor)->button(QDialogButtonBox::Cancel)->click();
    QTRY_VERIFY(editor.isNull());
    {
        WinixExplorerMainWindow reopened;
        reopened.openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
        auto *reopenedTabs = reopened.findChild<QTabBar *>(u"ribbonTabs"_s);
        QTRY_VERIFY(ribbonTab(*reopenedTabs, id) >= 0);
        QCOMPARE(reopenedTabs->tabText(ribbonTab(*reopenedTabs, id)), displayedName);
        auto *model = reopened.guiFactory()->container(id, &reopened);
        QVERIFY(model && model->actions().contains(action(reopened, u"toggle_filter"_s)));
        QVERIFY(reopened.activeViewContainer()->urlNavigator());
    }
    QProcess restarted;
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert(u"WINIXEXPLORER_CUSTOM_TAB_RESTART"_s, u"1"_s);
    restarted.setProcessEnvironment(environment);
    restarted.start(QCoreApplication::applicationFilePath(), {u"customRibbonTabs"_s});
    QVERIFY(restarted.waitForFinished(30000));
    const QByteArray restartOutput = restarted.readAllStandardOutput() + restarted.readAllStandardError();
    QCOMPARE(restarted.exitStatus(), QProcess::NormalExit);
    QVERIFY2(restarted.exitCode() == 0, restartOutput.constData());
    // Removing an ordinary tool from a custom tab works through the same editor.
    action(window, u"options_configure_toolbars"_s)->trigger();
    QTRY_VERIFY(toolbarEditor(window));
    editor = toolbarEditor(window);
    QVERIFY(selectToolbar(*editor, u"Ribbon – "_s + name));
    QVERIFY(moveEditorAction(*editor, filter->iconText()));
    editorButtons(*editor)->button(QDialogButtonBox::Ok)->click();
    QTRY_VERIFY(editor.isNull());
    auto *model = window.guiFactory()->container(id, &window);
    QVERIFY(model && !model->actions().contains(filter));
    {
        WinixExplorerMainWindow closing;
        closing.openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
        closing.show();
        action(closing, u"options_configure_toolbars"_s)->trigger();
        QTRY_VERIFY(toolbarEditor(closing));
        // Closing the main window with an editor open must release the draft safely.
    }
}

void RibbonIntegrationTest::customTabManagement()
{
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install Ribbon to exercise user tab management and large tools.");
    }
    window.openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
    window.resize(1260, 650);
    window.show();
    auto *tabs = window.findChild<QTabBar *>(u"ribbonTabs"_s);
    QVERIFY(tabs);
    const auto renamed = QString::fromUtf8("أدواتي الجديدة & <Tools>");
    auto displayed = renamed;
    displayed.replace(QLatin1Char('&'), u"&&"_s);
    if (qEnvironmentVariableIsSet("WINIXEXPLORER_MANAGED_TAB_RESTART")) {
        const bool deleted = qEnvironmentVariableIsSet("WINIXEXPLORER_MANAGED_TAB_DELETED");
        const auto id = qEnvironmentVariable("WINIXEXPLORER_MANAGED_TAB_ID");
        if (deleted) {
            QVERIFY(ribbonTab(*tabs, id) < 0);
            QVERIFY(!window.guiFactory()->container(id, &window));
        } else {
            const int index = ribbonTab(*tabs, id);
            QVERIFY(index >= 0);
            QCOMPARE(tabs->tabText(index), displayed);
            tabs->setCurrentIndex(index);
            auto *model = window.guiFactory()->container(id, &window);
            QVERIFY(model && model->actions().contains(action(window, u"sort_by_rating"_s)));
            QTRY_VERIFY(window.findChild<QToolButton *>(u"sort_by_rating"_s));
            QCOMPARE(window.findChild<QToolButton *>(u"sort_by_rating"_s)->toolButtonStyle(), Qt::ToolButtonTextUnderIcon);
        }
        return;
    }
    const auto saved = window.domDocument().cloneNode(true).toDocument();
    const auto local = window.localXMLFile();
    const auto restore = qScopeGuard([&] { KXMLGUIFactory::saveConfigFile(saved, local); });
    const auto originalName = u"Managed tools"_s;
    auto enterName = [](QDialog &editor, const QString &buttonId, const QString &name, const QString &expected = QString()) {
        auto *button = editor.findChild<QPushButton *>(buttonId);
        if (!button || !button->isEnabled()) {
            return false;
        }
        bool entered = false;
        QTimer::singleShot(0, &editor, [&editor, &name, &expected, &entered] {
            if (auto *dialog = editor.findChild<QInputDialog *>(u"ribbonTabNameDialog"_s)) {
                entered = expected.isEmpty() || dialog->textValue() == expected;
                dialog->setTextValue(name);
                dialog->accept();
            }
        });
        button->click();
        return entered;
    };
    auto *rating = action(window, u"sort_by_rating"_s);
    QVERIFY(rating);
    // Distinguish sort-by-Rating from the identically named optional column action.
    rating->setText(u"Test sort by Rating"_s);
    rating->setIconText(u"Rating"_s);
    auto *filter = action(window, u"toggle_filter"_s);
    auto *mode = action(window, u"view_mode"_s);
    QVERIFY(filter && mode);
    action(window, u"options_configure_toolbars"_s)->trigger();
    QTRY_VERIFY(toolbarEditor(window));
    QPointer<QDialog> editor = toolbarEditor(window);
    auto managementEnabled = [&editor](bool expected) {
        auto *rename = editor->findChild<QPushButton *>(u"ribbonRenameTab"_s);
        auto *remove = editor->findChild<QPushButton *>(u"ribbonDeleteTab"_s);
        return rename && remove && rename->isEnabled() == expected && remove->isEnabled() == expected;
    };
    QVERIFY(selectToolbar(*editor, u"Ribbon – Home"_s));
    QVERIFY(managementEnabled(false));
    QVERIFY(selectToolbar(*editor, u"Ribbon – Search Tools"_s));
    QVERIFY(managementEnabled(false));
    QVERIFY(enterName(*editor, u"ribbonAddTab"_s, originalName));
    QVERIFY(managementEnabled(true));
    QVERIFY(moveEditorAction(*editor, filter->text()));
    QVERIFY(moveEditorAction(*editor, rating->text()));
    QVERIFY(moveEditorAction(*editor, mode->text()));
    editorButtons(*editor)->button(QDialogButtonBox::Apply)->click();
    QString id;
    for (int i = 0; i < tabs->count(); ++i) {
        if (tabs->tabText(i) == originalName) {
            id = tabs->tabData(i).toString();
        }
    }
    QVERIFY(id.startsWith(u"ribbonCustom_"));
    tabs->setCurrentIndex(ribbonTab(*tabs, id));
    QTRY_VERIFY(window.findChild<QToolButton *>(u"sort_by_rating"_s));
    auto *filterButton = window.findChild<QToolButton *>(u"toggle_filter"_s);
    auto *ratingButton = window.findChild<QToolButton *>(u"sort_by_rating"_s);
    auto *modeButton = window.findChild<QToolButton *>(u"view_mode"_s);
    QVERIFY(filterButton && ratingButton && modeButton);
    for (auto *button : {filterButton, ratingButton, modeButton}) {
        QCOMPARE(button->toolButtonStyle(), Qt::ToolButtonTextUnderIcon);
        QCOMPARE(button->iconSize(), QSize(24, 24));
        QVERIFY(!button->icon().isNull());
        QVERIFY(button->property("ribbonLarge").toBool());
        QTRY_COMPARE(button->height(), filterButton->height());
        QTRY_COMPARE(button->y(), filterButton->y());
    }
    QVERIFY(ratingButton->isEnabled());
    ratingButton->click();
    QTRY_COMPARE(window.activeViewContainer()->view()->sortRole(), QByteArray("rating"));
    QTest::qWait(30); // Finish queued Ribbon rebuilds after Apply and the sort change.
    ratingButton = window.findChild<QToolButton *>(u"sort_by_rating"_s);
    modeButton = window.findChild<QToolButton *>(u"view_mode"_s);
    QVERIFY(ratingButton && modeButton);
    QVERIFY(rating->isChecked() && ratingButton->isChecked());
    QVERIFY(modeButton->menu() == mode->menu());
    auto *modeMenu = mode->menu();
    bool menuOpened = false;
    QTimer::singleShot(0, modeMenu, [modeMenu, &menuOpened] {
        menuOpened = modeMenu->isVisible();
        modeMenu->hide();
    });
    modeButton->showMenu();
    QVERIFY(menuOpened);

    // A native QWidgetAction stays interactive in its own full-height column.
    // Add it to the live model only; it is a test fixture, not a saved command.
    auto *interactive = new QWidgetAction(&window);
    interactive->setText(u"Interactive slider"_s);
    auto *slider = new QSlider(Qt::Horizontal);
    slider->setRange(0, 50);
    interactive->setDefaultWidget(slider);
    window.actionCollection()->addAction(u"ribbon_test_interactive"_s, interactive);
    auto *model = window.guiFactory()->container(id, &window);
    QVERIFY(model);
    model->addAction(interactive);
    QTRY_VERIFY(slider->isVisible());
    auto *cell = window.findChild<QWidget *>(u"ribbon_test_interactive"_s);
    QVERIFY(cell && cell->property("ribbonNativeControl").toBool() && cell->property("ribbonLarge").toBool());
    QSignalSpy changed(slider, &QSlider::valueChanged);
    slider->setValue(17);
    QCOMPARE(changed.count(), 1);
    tabs->setCurrentIndex(3);
    tabs->setCurrentIndex(ribbonTab(*tabs, id));
    QTRY_VERIFY(slider->isVisible());
    QCOMPARE(slider->value(), 17);
    model->removeAction(interactive);
    QTRY_VERIFY(!slider->isVisible());
    captureCustomization(window, u"large-user-tools.png"_s);

    // Pending tool changes survive renaming, and outer Cancel discards both.
    QVERIFY(moveEditorAction(*editor, filter->iconText()));
    QVERIFY(enterName(*editor, u"ribbonRenameTab"_s, renamed, originalName));
    QVERIFY(selectToolbar(*editor, u"Ribbon – "_s + renamed));
    QCOMPARE(tabs->tabText(ribbonTab(*tabs, id)), originalName);
    captureCustomization(*editor, u"rename-delete-controls.png"_s);
    editorButtons(*editor)->button(QDialogButtonBox::Cancel)->click();
    QTRY_VERIFY(editor.isNull());
    QVERIFY(window.guiFactory()->container(id, &window)->actions().contains(filter));
    QCOMPARE(tabs->tabText(ribbonTab(*tabs, id)), originalName);
    WinixExplorerMainWindow other;
    other.openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
    other.show();
    auto *otherTabs = other.findChild<QTabBar *>(u"ribbonTabs"_s);
    action(window, u"options_configure_toolbars"_s)->trigger();
    QTRY_VERIFY(toolbarEditor(window));
    editor = toolbarEditor(window);
    QVERIFY(selectToolbar(*editor, u"Ribbon – "_s + originalName));
    QVERIFY(enterName(*editor, u"ribbonRenameTab"_s, renamed, originalName));
    editorButtons(*editor)->button(QDialogButtonBox::Apply)->click();
    QCOMPARE(tabs->tabText(ribbonTab(*tabs, id)), displayed);
    QCOMPARE(otherTabs->tabText(ribbonTab(*otherTabs, id)), displayed);
    QVERIFY(window.guiFactory()->container(id, &window)->actions().contains(filter));
    QVERIFY(window.guiFactory()->container(id, &window)->actions().contains(rating));

    auto restartCheck = [&](bool deleted) {
        QProcess process;
        auto environment = QProcessEnvironment::systemEnvironment();
        environment.insert(u"WINIXEXPLORER_MANAGED_TAB_RESTART"_s, u"1"_s);
        environment.insert(u"WINIXEXPLORER_MANAGED_TAB_ID"_s, id);
        if (deleted) {
            environment.insert(u"WINIXEXPLORER_MANAGED_TAB_DELETED"_s, u"1"_s);
        }
        process.setProcessEnvironment(environment);
        process.start(QCoreApplication::applicationFilePath(), {u"customTabManagement"_s});
        if (!process.waitForFinished(30000)) {
            return false;
        }
        return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
    };
    QVERIFY(restartCheck(false));
    editor->findChild<QPushButton *>(u"ribbonDeleteTab"_s)->click();
    QVERIFY(!selectToolbar(*editor, u"Ribbon – "_s + renamed));
    QVERIFY(ribbonTab(*tabs, id) >= 0);
    editorButtons(*editor)->button(QDialogButtonBox::Cancel)->click();
    QTRY_VERIFY(editor.isNull());
    QVERIFY(ribbonTab(*tabs, id) >= 0);
    action(window, u"options_configure_toolbars"_s)->trigger();
    QTRY_VERIFY(toolbarEditor(window));
    editor = toolbarEditor(window);
    QVERIFY(selectToolbar(*editor, u"Ribbon – "_s + renamed));
    editor->findChild<QPushButton *>(u"ribbonDeleteTab"_s)->click();
    editorButtons(*editor)->button(QDialogButtonBox::Ok)->click();
    QTRY_VERIFY(editor.isNull());
    QTRY_VERIFY(ribbonTab(*tabs, id) < 0);
    QVERIFY(ribbonTab(*otherTabs, id) < 0);
    QVERIFY(!window.guiFactory()->container(id, &window));
    QVERIFY(window.activeViewContainer()->urlNavigator());
    QVERIFY(restartCheck(true));
}

void RibbonIntegrationTest::customTabCaptions()
{
    WinixExplorerMainWindow original;
    if (!ribbonLoaded(original)) {
        QSKIP("Install Ribbon to exercise wrapped tool captions.");
    }
    const auto saved = original.domDocument().cloneNode(true).toDocument();
    const auto local = original.localXMLFile();
    auto fixture = saved.cloneNode(true).toDocument();
    const auto id = u"ribbonCustom_caption_fixture"_s;
    auto toolbar = fixture.createElement(u"ToolBar"_s);
    toolbar.setAttribute(u"name"_s, id);
    toolbar.setAttribute(u"noMerge"_s, u"1"_s);
    toolbar.setAttribute(u"ribbonTitle"_s, u"Caption examples"_s);
    auto title = fixture.createElement(u"text"_s);
    title.appendChild(fixture.createTextNode(u"Ribbon – Caption examples"_s));
    toolbar.appendChild(title);
    const QStringList names{u"help_about_app"_s, u"file_close"_s, u"ribbon_copy_folder_path"_s,
        u"help_contents"_s, u"activate_tab_6"_s, u"ribbon_panes"_s, u"sort_by_rating"_s, u"copy_location"_s};
    for (const auto &name : names) {
        auto entry = fixture.createElement(u"Action"_s);
        entry.setAttribute(u"name"_s, name);
        toolbar.appendChild(entry);
    }
    fixture.documentElement().appendChild(toolbar);
    QVERIFY(KXMLGUIFactory::saveConfigFile(fixture, local));
    const auto restore = qScopeGuard([&] { KXMLGUIFactory::saveConfigFile(saved, local); });
    WinixExplorerMainWindow window;
    window.openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
    window.resize(1260, 650);
    window.show();
    auto *tabs = window.findChild<QTabBar *>(u"ribbonTabs"_s);
    QTRY_VERIFY(ribbonTab(*tabs, id) >= 0);
    tabs->setCurrentIndex(ribbonTab(*tabs, id));
    QTRY_VERIFY(window.findChild<QToolButton *>(u"ribbon_copy_folder_path"_s));
    for (const auto &name : names) {
        const auto currentButton = [&window, &name] { return window.findChild<QToolButton *>(name); };
        QVERIFY2(currentButton(), qPrintable(name));
        auto *native = action(window, name);
        QVERIFY(native);
        const auto source = native->iconText();
        const int expected = name == u"sort_by_rating" ? 1 : 2;
        // XMLGUI may finish restoring/replacing the buttons during a wait.
        QTRY_COMPARE(currentButton() ? currentButton()->text().count(QLatin1Char('\n')) + 1 : 0, expected);
        QTRY_VERIFY(currentButton() && currentButton()->height() >= currentButton()->iconSize().height()
                        + currentButton()->fontMetrics().size(Qt::TextShowMnemonic, currentButton()->text()).height());
        auto *button = currentButton();
        QCOMPARE(QString(button->text()).replace(QLatin1Char('\n'), QLatin1Char(' ')), source.simplified());
        QCOMPARE(native->iconText(), source);
        QCOMPARE(button->accessibleName(), QString(source).replace(QLatin1Char('\n'), QLatin1Char(' ')));
        QVERIFY(button->width() < 155);
        const QSize textSize = button->fontMetrics().size(Qt::TextShowMnemonic, button->text());
        QVERIFY(button->width() >= textSize.width());
    }
    captureCustomization(window, u"wrapped-captions.png"_s);

    auto *sample = new QAction(&window);
    sample->setText(u"Open additional application configuration and customization options"_s);
    window.actionCollection()->addAction(u"ribbon_caption_sample"_s, sample);
    auto *model = window.guiFactory()->container(id, &window);
    QVERIFY(model);
    model->addAction(sample);
    QTRY_VERIFY(window.findChild<QToolButton *>(u"ribbon_caption_sample"_s));
    auto *button = window.findChild<QToolButton *>(u"ribbon_caption_sample"_s);
    QTRY_COMPARE(button->text().count(QLatin1Char('\n')), 2);
    auto source = sample->iconText();
    QCOMPARE(QString(button->text()).replace(QLatin1Char('\n'), QLatin1Char(' ')), source);
    QTRY_VERIFY(button->height() >= button->iconSize().height()
                    + button->fontMetrics().size(Qt::TextShowMnemonic, button->text()).height());
    captureCustomization(window, u"three-line-caption.png"_s);
    const auto arabic = QString::fromUtf8("إعدادات التطبيق وخيارات العرض المتقدمة للمجلدات");
    sample->setIconText(arabic);
    QVERIFY(button->text().contains(QLatin1Char('\n')));
    QVERIFY(button->text().count(QLatin1Char('\n')) <= 2);
    QCOMPARE(QString(button->text()).replace(QLatin1Char('\n'), QLatin1Char(' ')), arabic);
    sample->setIconText(QString(70, QLatin1Char('A')));
    QCOMPARE(button->text().count(QLatin1Char('\n')), 2);
    QCOMPARE(QString(button->text()).remove(QLatin1Char('\n')), sample->iconText());
    sample->setIconText(u"Manual\nthree\nlines"_s);
    QCOMPARE(button->text(), sample->iconText());
    sample->setIconText(u"Copy && Paste tools"_s);
    QCOMPARE(QString(button->text()).replace(QLatin1Char('\n'), QLatin1Char(' ')), sample->iconText());
    auto font = button->font();
    font.setPointSizeF(font.pointSizeF() + 3);
    button->setFont(font);
    QVERIFY(button->text().count(QLatin1Char('\n')) <= 2);
    QCOMPARE(QString(button->text()).replace(QLatin1Char('\n'), QLatin1Char(' ')), sample->iconText());
    sample->setIconText(u"Rating"_s);
    QCOMPARE(button->text(), u"Rating"_s);
    QSignalSpy triggered(sample, &QAction::triggered);
    button->click();
    QCOMPARE(triggered.count(), 1);
    auto *page = window.findChild<QWidget *>(u"ribbonPage"_s);
    QVERIFY(page);
    window.resize(530, 650);
    QTRY_COMPARE(window.width(), 530);
    QTRY_VERIFY(button->isHidden());
    for (auto *control : page->findChildren<QToolButton *>()) {
        if (control->isVisible()) {
            QVERIFY(page->rect().contains(QRect(control->mapTo(page, QPoint()), control->size())));
        }
    }
    captureCustomization(window, u"custom-narrow.png"_s);
    window.resize(1260, 650);
    QTRY_VERIFY(button->isVisible());
}

void RibbonIntegrationTest::customizationUpgradesOldLayouts_data()
{
    QTest::addColumn<int>("version");
    QTest::newRow("version-3-context-tabs") << 3;
    QTest::newRow("version-4-native-search") << 4;
    QTest::newRow("version-5-visual-search") << 5;
}

void RibbonIntegrationTest::customizationUpgradesOldLayouts()
{
    QFETCH(int, version);
    WinixExplorerMainWindow original;
    if (!ribbonLoaded(original)) {
        QSKIP("Install Ribbon to exercise XMLGUI customization migration.");
    }
    const auto saved = original.domDocument().cloneNode(true).toDocument();
    const auto local = original.localXMLFile();
    auto legacy = saved.cloneNode(true).toDocument();
    auto root = legacy.documentElement();
    root.setAttribute(u"version"_s, version);
    auto bar = root.firstChildElement(u"ToolBar"_s);
    while (!bar.isNull()) {
        auto next = bar.nextSiblingElement(u"ToolBar"_s);
        const auto name = bar.attribute(u"name"_s);
        if (version == 3 && name.startsWith(u"ribbonContext_")) {
            root.removeChild(bar);
        } else if (version >= 4 && name == u"ribbonContext_search") {
            auto entry = bar.firstChildElement(u"Action"_s);
            while (!entry.isNull()) {
                const auto nextEntry = entry.nextSiblingElement(u"Action"_s);
                if (entry.attribute(u"name"_s).startsWith(u"ribbon_search_") && entry.attribute(u"name"_s) != u"ribbon_search_tools") {
                    bar.removeChild(entry);
                }
                entry = nextEntry;
            }
            auto filter = legacy.createElement(u"Action"_s);
            filter.setAttribute(u"name"_s, u"toggle_filter"_s);
            bar.appendChild(filter);
            if (version == 5) {
                // Older saved layouts may still reference the deferred buttons.
                for (const auto &id : {u"ribbon_search_current_folder"_s, u"ribbon_search_close"_s}) {
                    auto entry = legacy.createElement(u"Action"_s);
                    entry.setAttribute(u"name"_s, id);
                    bar.insertBefore(entry, bar.firstChildElement(u"Action"_s));
                }
            }
        } else if (name == u"ribbonContext_picture") {
            // A saved pre-V2 layout can expose and customize a deferred toolbar.
            bar.setAttribute(u"noEdit"_s, u"false"_s);
            auto filter = legacy.createElement(u"Action"_s);
            filter.setAttribute(u"name"_s, u"toggle_filter"_s);
            bar.appendChild(filter);
        } else if (name == u"ribbonView") {
            auto filter = legacy.createElement(u"Action"_s);
            filter.setAttribute(u"name"_s, u"toggle_filter"_s);
            bar.appendChild(filter);
        } else if (name == u"ribbonShare") {
            auto entry = bar.firstChildElement(u"Action"_s);
            while (!entry.isNull()) {
                auto nextEntry = entry.nextSiblingElement(u"Action"_s);
                if (entry.attribute(u"name"_s) == u"ribbon_email") {
                    bar.removeChild(entry);
                }
                entry = nextEntry;
            }
        }
        bar = next;
    }
    auto custom = legacy.createElement(u"ToolBar"_s);
    custom.setAttribute(u"name"_s, u"ribbonCustom_migration"_s);
    custom.setAttribute(u"ribbonTitle"_s, u"Migration tools"_s);
    custom.setAttribute(u"noMerge"_s, u"1"_s);
    auto label = legacy.createElement(u"text"_s);
    label.appendChild(legacy.createTextNode(u"Ribbon – Migration tools"_s));
    custom.appendChild(label);
    root.appendChild(custom);
    QVERIFY(KXMLGUIFactory::saveConfigFile(legacy, local));
    const auto restore = qScopeGuard([&] { KXMLGUIFactory::saveConfigFile(saved, local); });
    WinixExplorerMainWindow migrated;
    auto *view = migrated.guiFactory()->container(u"ribbonView"_s, &migrated);
    QVERIFY(view && view->actions().contains(action(migrated, u"toggle_filter"_s)));
    auto *share = migrated.guiFactory()->container(u"ribbonShare"_s, &migrated);
    QVERIFY(share && !share->actions().contains(action(migrated, u"ribbon_email"_s)));
    QVERIFY(migrated.guiFactory()->container(u"ribbonContext_picture"_s, &migrated));
    auto *search = migrated.guiFactory()->container(u"ribbonContext_search"_s, &migrated);
    QVERIFY(search);
    QVERIFY(search->actions().contains(action(migrated, u"ribbon_search_tools"_s)));
    QVERIFY(!action(migrated, u"ribbon_search_current_folder"_s)->isVisible());
    QVERIFY(!action(migrated, u"ribbon_search_close"_s)->isVisible());
    if (version >= 4) {
        QVERIFY(search->actions().contains(action(migrated, u"toggle_filter"_s)));
    }
    auto *tabs = migrated.findChild<QTabBar *>(u"ribbonTabs"_s);
    QTRY_VERIFY(ribbonTab(*tabs, u"ribbonCustom_migration"_s) >= 0);
    action(migrated, u"options_configure_toolbars"_s)->trigger();
    QTRY_VERIFY(toolbarEditor(migrated));
    QPointer<QDialog> editor = toolbarEditor(migrated);
    for (const auto &title : deferredContextTitles) {
        QVERIFY2(!selectToolbar(*editor, u"Ribbon – "_s + title), qPrintable(title));
    }
    QVERIFY(selectToolbar(*editor, u"Ribbon – Computer"_s));
    QVERIFY(selectToolbar(*editor, u"Ribbon – Search Tools"_s));
    editorButtons(*editor)->button(QDialogButtonBox::Apply)->click();
    editor->close();
    QTRY_VERIFY(editor.isNull());
    if (version >= 4) {
        auto *picture = migrated.guiFactory()->container(u"ribbonContext_picture"_s, &migrated);
        QVERIFY(picture && picture->actions().contains(action(migrated, u"toggle_filter"_s)));
    }
    action(migrated, u"options_configure_toolbars"_s)->trigger();
    QTRY_VERIFY(toolbarEditor(migrated));
    editor = toolbarEditor(migrated);
    for (const auto &title : deferredContextTitles) {
        QVERIFY2(!selectToolbar(*editor, u"Ribbon – "_s + title), qPrintable(title));
    }
    editor->close();
}

static const QStringList computerIds{
    u"thispc_add_folder"_s, u"thispc_add_network_location"_s,
    u"thispc_add_encrypted_container"_s, u"thispc_add_encrypted_drive"_s,
    u"thispc_properties"_s, u"thispc_manage_disks"_s, u"thispc_refresh"_s,
};

static QAction *locationAction(WinixExplorerView *view, const QString &id)
{
    for (auto *entry : view->locationActions()) {
        if (entry->objectName() == id) {
            return entry;
        }
    }
    return nullptr;
}

static int computerTab(QTabBar &tabs)
{
    for (int i = 0; i < tabs.count(); ++i) {
        if (tabs.tabData(i) == u"computer"_s) {
            return i;
        }
    }
    return -1;
}

void RibbonIntegrationTest::computerCommands()
{
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window)) {
        QSKIP("Install Ribbon and This PC to exercise Computer commands.");
    }
    if (!ThisPc::plugin()) {
        // Customizable proxies must remain harmless without the optional location plugin.
        for (const auto &id : computerIds) {
            QVERIFY(action(window, id));
            QVERIFY(!action(window, id)->isEnabled());
        }
        window.openDirectories({ThisPc::url()}, false);
        QCOMPARE(window.activeViewContainer()->url(), QUrl::fromLocalFile(QDir::homePath()));
        QVERIFY(window.activeViewContainer()->view()->locationActions().isEmpty());
        return;
    }
    window.openDirectories({ThisPc::url()}, false);
    window.resize(1260, 650);
    window.show();
    auto *view = window.activeViewContainer()->view();
    auto *tabs = window.findChild<QTabBar *>(u"ribbonTabs"_s);
    QVERIFY(tabs);
    QTRY_VERIFY(computerTab(*tabs) >= 0);
    tabs->setCurrentIndex(computerTab(*tabs));
    auto *model = window.guiFactory()->container(u"ribbonComputer"_s, &window);
    QVERIFY(model);
    QStringList ids;
    for (const auto *entry : model->actions()) {
        ids.append(entry->objectName());
    }
    QCOMPARE(ids, computerIds);
    if (qEnvironmentVariableIsSet("WINIXEXPLORER_COMPUTER_LEGACY_CUSTOMIZATION")) {
        auto *viewModel = window.guiFactory()->container(u"ribbonView"_s, &window);
        auto *shareModel = window.guiFactory()->container(u"ribbonShare"_s, &window);
        QVERIFY(viewModel && viewModel->actions().contains(action(window, u"toggle_filter"_s)));
        QVERIFY(shareModel && !shareModel->actions().contains(action(window, u"ribbon_email"_s)));
    }
    QCOMPARE(view->locationActions().size(), 7);
    for (int i = 0; i < computerIds.size(); ++i) {
        const auto &id = computerIds.at(i);
        auto *source = locationAction(view, id);
        auto *proxy = action(window, id);
        QVERIFY(source && proxy && source != proxy);
        auto *button = window.findChild<QToolButton *>(id);
        QTRY_VERIFY(window.findChild<QToolButton *>(id) && window.findChild<QToolButton *>(id)->isVisible());
        button = window.findChild<QToolButton *>(id);
        QCOMPARE(proxy->isEnabled(), source->isEnabled());
        QCOMPARE(button->isEnabled(), source->isEnabled());
        QCOMPARE(button->iconSize(), QSize(24, 24));
        QCOMPARE(button->toolButtonStyle(), Qt::ToolButtonTextUnderIcon);
        QVERIFY(!proxy->toolTip().isEmpty());
        QVERIFY(!button->icon().pixmap(button->iconSize()).isNull());
    }
    QStringList groups;
    for (auto *caption : window.findChildren<QLabel *>(u"ribbonGroupCaption"_s)) {
        groups.append(caption->text());
    }
    QCOMPARE(groups, (QStringList{u"Add"_s, u"Encrypted Storage"_s, u"System"_s}));
    auto *page = window.findChild<QWidget *>(u"ribbonPage"_s);
    QVERIFY(page);
    const int computerHeight = page->height();
    tabs->setCurrentIndex(2);
    QTRY_VERIFY(window.findChild<QToolButton *>(u"ribbon_share"_s));
    QCOMPARE(page->height(), computerHeight);
    tabs->setCurrentIndex(computerTab(*tabs));

    auto *source = locationAction(view, u"thispc_refresh"_s);
    auto *proxy = action(window, u"thispc_refresh"_s);
    source->setEnabled(false);
    QVERIFY(!proxy->isEnabled());
    QVERIFY(!window.findChild<QToolButton *>(u"thispc_refresh"_s)->isEnabled());
    source->setEnabled(true);
    QSignalSpy refreshed(source, &QAction::triggered);
    window.findChild<QToolButton *>(u"thispc_refresh"_s)->click();
    QCOMPARE(refreshed.count(), 1);

    const auto shots = qEnvironmentVariable("WINIXEXPLORER_COMPUTER_SCREENSHOTS");
    if (!shots.isEmpty()) {
        QTest::qWait(100);
        QVERIFY(window.grab().save(QDir(shots).filePath(u"computer-wide.png"_s)));
    }
    window.resize(530, 650);
    QTRY_VERIFY(window.findChild<QToolButton *>(u"thispc_refresh"_s)->isHidden());
    QVERIFY(!page->findChild<QScrollBar *>());
    for (const auto &id : computerIds) {
        auto *button = window.findChild<QToolButton *>(id);
        QVERIFY(button);
        if (button->isVisible()) {
            QVERIFY(page->rect().contains(QRect(button->mapTo(page, QPoint()), button->size())));
        }
    }
    if (!shots.isEmpty()) {
        QVERIFY(window.grab().save(QDir(shots).filePath(u"computer-narrow.png"_s)));
    }
}

void RibbonIntegrationTest::computerDialogs()
{
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window) || !ThisPc::plugin()) {
        QSKIP("Install Ribbon and This PC to exercise Computer dialogs.");
    }
    window.openDirectories({ThisPc::url()}, false);
    window.show();
    auto *tabs = window.findChild<QTabBar *>(u"ribbonTabs"_s);
    QTRY_VERIFY(computerTab(*tabs) >= 0);
    tabs->setCurrentIndex(computerTab(*tabs));
    const bool nativeDisabled = QCoreApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    const auto restore = qScopeGuard([nativeDisabled] { QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, nativeDisabled); });
    for (const auto &id : {u"thispc_add_folder"_s, u"thispc_add_encrypted_container"_s}) {
        bool matched = false;
        QTimer closer;
        closer.setInterval(10);
        connect(&closer, &QTimer::timeout, &window, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (dialog) {
                closer.stop();
                matched = id == u"thispc_add_folder"_s ? qobject_cast<KFilePlaceEditDialog *>(dialog) != nullptr
                                                       : qobject_cast<QFileDialog *>(dialog) != nullptr;
                dialog->reject();
            }
        });
        closer.start();
        auto *button = window.findChild<QToolButton *>(id);
        QVERIFY(button && button->isEnabled());
        QSignalSpy triggered(locationAction(window.activeViewContainer()->view(), id), &QAction::triggered);
        button->click();
        QVERIFY(matched);
        QCOMPARE(triggered.count(), 1);
    }
    // Optional external launch fixtures record the existing This PC launch paths.
    if (qEnvironmentVariableIsSet("WINIXEXPLORER_COMPUTER_LAUNCH_FIXTURES")) {
        for (const auto &pair : {qMakePair(u"thispc_add_network_location"_s, u"network-launched"_s),
                                  qMakePair(u"thispc_properties"_s, u"properties-launched"_s),
                                  qMakePair(u"thispc_manage_disks"_s, u"disks-launched"_s)}) {
            QVERIFY(action(window, pair.first)->isEnabled());
            action(window, pair.first)->trigger();
            QTRY_VERIFY(QFileInfo::exists(QDir(qEnvironmentVariable("XDG_STATE_HOME")).filePath(pair.second)));
        }
    }
}

void RibbonIntegrationTest::computerRouting()
{
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window) || !ThisPc::plugin()) {
        QSKIP("Install Ribbon and This PC to exercise Computer routing.");
    }
    window.openDirectories({ThisPc::url()}, false);
    window.show();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    auto *first = window.activeViewContainer();
    auto *firstRefresh = locationAction(first->view(), u"thispc_refresh"_s);
    QVERIFY(firstRefresh);
    QSignalSpy firstSpy(firstRefresh, &QAction::triggered);
    window.openNewTabAndActivate(ThisPc::url());
    auto *second = window.activeViewContainer();
    QVERIFY(first != second);
    auto *secondRefresh = locationAction(second->view(), u"thispc_refresh"_s);
    QVERIFY(secondRefresh && secondRefresh != firstRefresh);
    QSignalSpy secondSpy(secondRefresh, &QAction::triggered);
    action(window, u"thispc_refresh"_s)->trigger();
    QCOMPARE(firstSpy.count(), 0);
    QCOMPARE(secondSpy.count(), 1);
    action(window, u"activate_tab_0"_s)->trigger();
    QCOMPARE(window.activeViewContainer(), first);
    action(window, u"thispc_refresh"_s)->trigger();
    QCOMPARE(firstSpy.count(), 1);
    QCOMPARE(secondSpy.count(), 1);

    action(window, u"split_view_menu"_s)->trigger();
    auto *split = window.activeViewContainer();
    QVERIFY(split != first);
    auto *splitRefresh = locationAction(split->view(), u"thispc_refresh"_s);
    QVERIFY(splitRefresh);
    QSignalSpy splitSpy(splitRefresh, &QAction::triggered);
    action(window, u"thispc_refresh"_s)->trigger();
    QCOMPARE(splitSpy.count(), 1);
    QCOMPARE(firstSpy.count(), 1);
    first->view()->setFocus();
    QTRY_COMPARE(window.activeViewContainer(), first);
    action(window, u"thispc_refresh"_s)->trigger();
    QCOMPARE(firstSpy.count(), 2);
    QCOMPARE(splitSpy.count(), 1);
    first->setUrl(QUrl::fromLocalFile(QDir::homePath()));
    QTRY_VERIFY(!action(window, u"thispc_refresh"_s)->isEnabled());
    QVERIFY(first->view()->locationActions().isEmpty());
    firstRefresh->setEnabled(false); // Changes in a hidden source cannot enable the inactive proxy.
    QVERIFY(!action(window, u"thispc_refresh"_s)->isEnabled());
    action(window, u"thispc_refresh"_s)->trigger();
    QCOMPARE(splitSpy.count(), 1);
}

void RibbonIntegrationTest::computerCustomization()
{
    WinixExplorerMainWindow window;
    if (!ribbonLoaded(window) || !ThisPc::plugin()) {
        QSKIP("Install Ribbon and This PC to exercise Computer customization.");
    }
    window.openDirectories({ThisPc::url()}, false);
    window.show();
    auto *tabs = window.findChild<QTabBar *>(u"ribbonTabs"_s);
    QTRY_VERIFY(computerTab(*tabs) >= 0);
    tabs->setCurrentIndex(computerTab(*tabs));
    action(window, u"options_configure_toolbars"_s)->trigger();
    QTRY_VERIFY(toolbarEditor(window));
    QPointer<QDialog> editor = toolbarEditor(window);
    QCOMPARE(editor->objectName(), u"ribbonCustomization"_s);
    auto *chooser = editor->findChild<QComboBox *>();
    QVERIFY(chooser);
    int index = -1;
    for (int i = 0; i < chooser->count(); ++i) {
        if (chooser->itemText(i).startsWith(u"Ribbon – Computer")) {
            index = i;
        }
    }
    QVERIFY(index >= 0);
    chooser->setCurrentIndex(index);
    Q_EMIT chooser->activated(index);
    auto *refresh = action(window, u"thispc_refresh"_s);
    auto *active = findListWith(*editor, refresh->iconText());
    QVERIFY(active);
    auto *item = active->findItems(refresh->iconText(), Qt::MatchExactly).first();
    active->setCurrentItem(item);
    Q_EMIT active->itemDoubleClicked(item);
    auto *buttons = editorButtons(*editor);
    QVERIFY(buttons->button(QDialogButtonBox::Apply)->isEnabled());
    buttons->button(QDialogButtonBox::Apply)->click();
    QTRY_VERIFY(!window.findChild<QToolButton *>(u"thispc_refresh"_s));
    editor->close();
    QTRY_VERIFY(editor.isNull());
    {
        WinixExplorerMainWindow reopened;
        auto *model = reopened.guiFactory()->container(u"ribbonComputer"_s, &reopened);
        QVERIFY(model && !model->actions().contains(action(reopened, u"thispc_refresh"_s)));
    }
    action(window, u"options_configure_toolbars"_s)->trigger();
    QTRY_VERIFY(toolbarEditor(window));
    editor = toolbarEditor(window);
    chooser = editor->findChild<QComboBox *>();
    chooser->setCurrentIndex(index);
    Q_EMIT chooser->activated(index);
    auto *available = findListWith(*editor, refresh->text());
    QVERIFY(available);
    item = available->findItems(refresh->text(), Qt::MatchExactly).first();
    available->setCurrentItem(item);
    Q_EMIT available->itemDoubleClicked(item);
    buttons = editorButtons(*editor);
    buttons->button(QDialogButtonBox::Apply)->click();
    QTRY_VERIFY(window.findChild<QToolButton *>(u"thispc_refresh"_s));
    editor->close();
    QTRY_VERIFY(editor.isNull());
    WinixExplorerMainWindow restored;
    auto *model = restored.guiFactory()->container(u"ribbonComputer"_s, &restored);
    QVERIFY(model && model->actions().contains(action(restored, u"thispc_refresh"_s)));
}

QTEST_MAIN(RibbonIntegrationTest)
#include "ribbonintegrationtest.moc"
