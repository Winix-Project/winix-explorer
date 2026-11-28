// SPDX-License-Identifier: GPL-2.0-or-later

#include "kitemviews/kfileitemmodel.h"
#include "kitemviews/kitemlistcontainer.h"
#include "kitemviews/kitemlistcontroller.h"
#include "kitemviews/kitemlistselectionmanager.h"
#include "kitemviews/kitemlistview.h"
#include "plugins/explorerexperiencehost.h"
#include "views/winixexplorerview.h"

#include <KPropertiesDialog>
#include <KConfigGroup>
#include <KSharedConfig>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QGraphicsView>
#include <QPointer>
#include <QProxyStyle>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QStyleFactory>
#include <QTemporaryDir>
#include <QTest>

class ActivationStyle : public QProxyStyle
{
public:
    explicit ActivationStyle(bool singleClick)
        : QProxyStyle(QStyleFactory::create(QStringLiteral("Fusion")))
        , m_singleClick(singleClick)
    {
    }
    int styleHint(StyleHint hint, const QStyleOption *option = nullptr, const QWidget *widget = nullptr,
                  QStyleHintReturn *data = nullptr) const override
    {
        return hint == SH_ItemView_ActivateItemOnSingleClick ? m_singleClick : QProxyStyle::styleHint(hint, option, widget, data);
    }
private:
    bool m_singleClick;
};

class AltDoubleClickTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(!qEnvironmentVariableIsSet("WINIX_EXPERIENCE_TEST_PROFILE"));
        if (qEnvironmentVariableIsSet("WINIX_DISABLE_ALT_PROPERTIES")) {
            KConfigGroup settings(KSharedConfig::openConfig(QStringLiteral("winixexplorerrc")), QStringLiteral("ExplorerExperience"));
            settings.writeEntry("AltDoubleClickProperties", false);
            QVERIFY(settings.sync());
        }
        QCOMPARE(WinixExplorer::ExplorerExperience::usesAltDoubleClickForProperties(), qEnvironmentVariableIsSet("WINIX_EXPECT_ALT_PROPERTIES"));
    }

    void propertiesInEveryLayout_data()
    {
        QTest::addColumn<int>("mode");
        QTest::addColumn<bool>("singleClick");
        QTest::addColumn<bool>("folder");
        for (int mode = WinixExplorerView::IconsView; mode <= WinixExplorerView::ContentView; ++mode) {
            for (bool single : {false, true}) {
                for (bool folder : {false, true}) {
                    QTest::newRow(qPrintable(QStringLiteral("mode-%1-single-%2-folder-%3").arg(mode).arg(single).arg(folder))) << mode << single << folder;
                }
            }
        }
    }

    void propertiesInEveryLayout()
    {
        QFETCH(int, mode);
        QFETCH(bool, singleClick);
        QFETCH(bool, folder);
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QVERIFY(QDir(directory.path()).mkdir(QStringLiteral("folder")));
        QFile file(directory.filePath(QStringLiteral("example.txt")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("example\n"), 8);
        file.close();
        const QUrl directoryUrl = QUrl::fromLocalFile(directory.path());
        const QUrl targetUrl = QUrl::fromLocalFile(directory.filePath(folder ? QStringLiteral("folder") : QStringLiteral("example.txt")));
        ActivationStyle style(singleClick);
        WinixExplorerView view(directoryUrl, nullptr);
        view.resize(1000, 700);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QTRY_COMPARE(view.itemsCount(), 2);
        view.setViewMode(static_cast<WinixExplorerView::Mode>(mode));
        auto *container = view.findChild<KItemListContainer *>();
        QVERIFY(container);
        auto *controller = container->controller();
        auto *itemView = controller->view();
        auto *model = qobject_cast<KFileItemModel *>(controller->model());
        QVERIFY(model);
        itemView->setStyle(&style);
        controller->setMouseDoubleClickAction(KItemListController::ActivateAndExpandItem);
        auto *graphics = container->findChild<QGraphicsView *>();
        QVERIFY(graphics);
        const int index = model->index(targetUrl);
        QVERIFY(index >= 0);
        QTRY_VERIFY(!itemView->itemContextRect(index).isEmpty());
        // Click the item's icon/label, through the actual QWidget -> scene event path.
        const QPoint pos = graphics->mapFromScene(itemView->mapToScene(itemView->itemContextRect(index).center()));
        QVERIFY(graphics->viewport()->rect().contains(pos));
        view.selectAll();
        QCOMPARE(view.selectedItemsCount(), 2);
        QSignalSpy activated(&view, &WinixExplorerView::itemActivated);
        QSignalSpy properties(controller, &KItemListController::itemPropertiesRequested);
        const bool enabled = WinixExplorer::ExplorerExperience::usesAltDoubleClickForProperties();

        QTest::mouseClick(graphics->viewport(), Qt::LeftButton, Qt::AltModifier, pos);
        QCOMPARE(properties.size(), 0);
        QCOMPARE(activated.size(), singleClick && !enabled ? 1 : 0);
        QTest::mouseDClick(graphics->viewport(), Qt::LeftButton, Qt::AltModifier, pos);
        // Releasing Alt before the last mouse release must not activate the item.
        QTest::mouseRelease(graphics->viewport(), Qt::LeftButton, Qt::NoModifier, pos);
        QCOMPARE(properties.size(), enabled ? 1 : 0);
        QCOMPARE(activated.size(), enabled ? 0 : 1);
        QCOMPARE(view.url(), directoryUrl);
        if (enabled) {
            auto dialogs = view.findChildren<KPropertiesDialog *>();
            QCOMPARE(dialogs.size(), 1);
            QPointer<KPropertiesDialog> dialog = dialogs.first();
            QVERIFY(dialog->isVisible());
            QCOMPARE(dialog->items().size(), 1);
            QCOMPARE(dialog->url(), targetUrl);
            QVERIFY(!model->isExpanded(index));
            const auto shots = qEnvironmentVariable("WINIX_ALT_PROPERTIES_SHOTS");
            if (!shots.isEmpty() && mode == WinixExplorerView::IconsView && !singleClick) {
                QDir().mkpath(shots);
                dialog->grab().save(shots + (folder ? QStringLiteral("/folder.png") : QStringLiteral("/file.png")));
            }
            dialog->reject();
            QTRY_VERIFY(dialog.isNull());
        } else {
            QVERIFY(view.findChildren<KPropertiesDialog *>().isEmpty());
        }
        // Ordinary double-click retains activation after dismissing Properties.
        activated.clear();
        controller->setMouseDoubleClickAction(KItemListController::ActivateItemOnly);
        QTest::mouseClick(graphics->viewport(), Qt::LeftButton, Qt::NoModifier, pos);
        QTest::mouseDClick(graphics->viewport(), Qt::LeftButton, Qt::NoModifier, pos);
        QTest::mouseRelease(graphics->viewport(), Qt::LeftButton, Qt::NoModifier, pos);
        QVERIFY(!activated.isEmpty());
        QCOMPARE(properties.size(), enabled ? 1 : 0);
        // The style is stack-owned and must outlive its use by the graphics widget.
        itemView->setStyle(nullptr);
    }

    void otherGestures()
    {
        if (!WinixExplorer::ExplorerExperience::usesAltDoubleClickForProperties()) {
            QSKIP("Requires the optional policy.");
        }
        QTemporaryDir directory;
        QVERIFY(QDir(directory.path()).mkdir(QStringLiteral("folder")));
        ActivationStyle style(false);
        WinixExplorerView view(QUrl::fromLocalFile(directory.path()), nullptr);
        view.resize(900, 600);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QTRY_COMPARE(view.itemsCount(), 1);
        auto *container = view.findChild<KItemListContainer *>();
        auto *controller = container->controller();
        auto *itemView = controller->view();
        auto *graphics = container->findChild<QGraphicsView *>();
        QVERIFY(graphics);
        itemView->setStyle(&style);
        QSignalSpy properties(controller, &KItemListController::itemPropertiesRequested);
        const QPoint item = graphics->mapFromScene(itemView->mapToScene(itemView->itemContextRect(0).center()));
        const QPoint background(graphics->viewport()->width() - 30, graphics->viewport()->height() - 30);
        QTest::mouseDClick(graphics->viewport(), Qt::LeftButton, Qt::AltModifier, background);
        QTest::mouseRelease(graphics->viewport(), Qt::LeftButton, Qt::AltModifier, background);
        QTest::mouseDClick(graphics->viewport(), Qt::MiddleButton, Qt::AltModifier, item);
        QTest::mouseRelease(graphics->viewport(), Qt::MiddleButton, Qt::AltModifier, item);
        for (auto modifiers : {Qt::KeyboardModifiers(Qt::ControlModifier | Qt::AltModifier), Qt::KeyboardModifiers(Qt::ShiftModifier | Qt::AltModifier)}) {
            QTest::mouseDClick(graphics->viewport(), Qt::LeftButton, modifiers, item);
            QTest::mouseRelease(graphics->viewport(), Qt::LeftButton, modifiers, item);
        }
        QCOMPARE(properties.size(), 0);
        QVERIFY(view.findChildren<KPropertiesDialog *>().isEmpty());
        itemView->setStyle(nullptr);
    }
};

QTEST_MAIN(AltDoubleClickTest)
#include "altdoubleclicktest.moc"
