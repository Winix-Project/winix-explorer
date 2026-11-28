// SPDX-License-Identifier: GPL-2.0-or-later
#include "winixexplorer_generalsettings.h"
#include "winixexplorermainwindow.h"
#include "winixexplorerviewcontainer.h"
#include "plugins/experiencecolors.h"
#include "views/winixexplorerview.h"

#include <KActionCollection>
#include <KLocalizedString>
#include <QDockWidget>
#include <QFile>
#include <QLabel>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QScrollBar>
#include <QSettings>
#include <QSignalSpy>
#include <QTabBar>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>

class PaneSwitchTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void initTestCase()
    {
        KLocalizedString::setApplicationDomain("winixexplorer");
        GeneralSettings::self()->setVersion(202);
        GeneralSettings::self()->setLockPanels(true);
    }

    void optionalIntegration()
    {
        WinixExplorerMainWindow window;
        // Each row owns its panel layout; do not restore the previous row's
        // deliberately moved/tabified docks in the next fresh window.
        window.resetAutoSaveSettings();
        window.show();
        auto *preview = window.findChild<QDockWidget *>(QStringLiteral("winixPreviewDock"));
        const bool available = window.actionCollection()->action(QStringLiteral("switch_to_preview_pane"));
        if (qEnvironmentVariableIsSet("WINIX_EXPECT_PANE_SWITCH")) {
            QCOMPARE(available, qEnvironmentVariableIntValue("WINIX_EXPECT_PANE_SWITCH") != 0);
        }
        if (available) {
            QVERIFY(preview);
            return;
        }
        QVERIFY(!window.actionCollection()->action(QStringLiteral("switch_to_details_pane")));
        if (auto *details = window.findChild<QDockWidget *>(QStringLiteral("infoDock"))) {
            details->show();
            auto *button = details->findChild<QToolButton *>(QStringLiteral("paneSwitchButton"));
            QVERIFY(button);
            QVERIFY(!button->isVisible());
        }
        if (preview) {
            preview->show();
            auto *button = preview->findChild<QToolButton *>(QStringLiteral("paneSwitchButton"));
            if (button) {
                QVERIFY(!button->isVisible());
            }
        }
    }

    void switching_data()
    {
        QTest::addColumn<bool>("dark");
        QTest::addColumn<bool>("rtl");
        QTest::newRow("Dark-ltr") << true << false;
        QTest::newRow("Dark-rtl") << true << true;
        QTest::newRow("System-ltr") << false << false;
        QTest::newRow("System-rtl") << false << true;
    }

    void switching()
    {
        QFETCH(bool, dark);
        QFETCH(bool, rtl);
        const QString config = qEnvironmentVariable("WINIX_COLOR_CONFIG");
        if (!config.isEmpty()) {
            QSettings settings(config, QSettings::IniFormat);
            settings.setValue(QStringLiteral("Appearance/Mode"), dark ? "Dark" : "System");
            settings.sync();
        }
        QTemporaryDir fixture;
        QVERIFY(fixture.isValid());
        QFile text(fixture.filePath(QStringLiteral("Sample.txt")));
        QVERIFY(text.open(QIODevice::WriteOnly));
        text.write(QByteArray("A line of preview text.\n").repeated(200));
        text.close();
        QFile unsupported(fixture.filePath(QStringLiteral("Broken.pdf")));
        QVERIFY(unsupported.open(QIODevice::WriteOnly));
        unsupported.write("%PDF-1.7\nThis deliberately damaged fixture cannot be rendered.\n");
        unsupported.close();
        QVERIFY(QDir().mkpath(fixture.filePath(QStringLiteral("Folder"))));

        WinixExplorerMainWindow window;
        // Each row owns its panel layout; do not restore the previous row's
        // deliberately moved/tabified docks in the next fresh window.
        window.resetAutoSaveSettings();
        window.setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        window.resize(1200, 700);
        window.openDirectories({QUrl::fromLocalFile(fixture.path())}, false);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *preview = window.findChild<QDockWidget *>(QStringLiteral("winixPreviewDock"));
        auto *toPreview = window.actionCollection()->action(QStringLiteral("switch_to_preview_pane"));
        if (!preview || !toPreview) {
            QSKIP("Requires the optional PreviewPaneSwitch plugin; optionalIntegration checks its absence.");
        }
        if (!config.isEmpty() && qApp->property("winix.colors.mode").isValid()) {
            QTRY_COMPARE(WinixExplorer::Colors::dark(), dark);
        }
        auto *details = window.findChild<QDockWidget *>(QStringLiteral("infoDock"));
        QVERIFY(details);
        for (const auto *name : {"terminalDock", "foldersDock"}) {
            if (auto *dock = window.findChild<QDockWidget *>(QLatin1String(name))) {
                dock->hide();
            }
        }
        preview->hide();
        details->show();
        window.resizeDocks({details}, {380}, Qt::Horizontal);
        auto *detailsButton = details->findChild<QToolButton *>(QStringLiteral("paneSwitchButton"));
        auto *previewButton = preview->findChild<QToolButton *>(QStringLiteral("paneSwitchButton"));
        QVERIFY(detailsButton && previewButton);
        auto *view = window.activeViewContainer()->view();
        QTRY_COMPARE(view->itemsCount(), 3);
        const auto checkButton = [](QToolButton *button, QDockWidget *dock) {
            QTRY_VERIFY_WITH_TIMEOUT(button->isVisible() && button->isEnabled(), 1000);
            QCOMPARE(button->toolButtonStyle(), Qt::ToolButtonIconOnly);
            QVERIFY(!button->icon().isNull());
            const auto pixels = button->icon().pixmap(QSize(18, 18)).toImage();
            QCOMPARE(pixels.pixelColor(0, 0).alpha(), 0);
            QVERIFY(!button->toolTip().isEmpty());
            QVERIFY(!button->accessibleName().isEmpty());
            QVERIFY(button->mapTo(dock, button->rect().center()).x() > dock->width() / 2);
            QCOMPARE(button->size(), QSize(26, 26));
            QCOMPARE(button->mapTo(dock->widget(), QPoint()), QPoint(dock->widget()->width() - 34, 8));
        };
        const auto swap = [&](QDockWidget *from, QDockWidget *to, QToolButton *button) {
            checkButton(button, from);
            const int width = from->width();
            const auto area = window.dockWidgetArea(from);
            const auto position = button->mapTo(&window, QPoint());
            button->setFocus(Qt::MouseFocusReason);
            QTest::mouseClick(button, Qt::LeftButton);
            QTRY_VERIFY(from->isHidden() && to->isVisible());
            QVERIFY(!window.tabifiedDockWidgets(to).contains(from));
            for (auto *tabs : window.findChildren<QTabBar *>()) {
                if (tabs->parentWidget() != &window) {
                    continue; // The folder tab bar is unrelated to dock tabs.
                }
                QVERIFY(!tabs->isVisible());
            }
            // Wayland may leave this test window inactive; inspect its retained
            // focus target as well, instead of requiring compositor activation.
            QTRY_VERIFY(window.focusWidget() == view || view->isAncestorOf(window.focusWidget()));
            QTRY_VERIFY(qAbs(to->width() - width) <= 1);
            QCOMPARE(window.dockWidgetArea(to), area);
            QVERIFY(!from->toggleViewAction()->isChecked());
            QVERIFY(to->toggleViewAction()->isChecked());
            auto *replacement = to->findChild<QToolButton *>(QStringLiteral("paneSwitchButton"));
            QVERIFY(replacement);
            QTRY_COMPARE_WITH_TIMEOUT(replacement->mapTo(&window, QPoint()), position, 1000);
        };
        const auto capture = [&](const QString &label) {
            const QString out = qEnvironmentVariable("WINIX_PANE_SHOTS");
            if (!out.isEmpty()) {
                // Baloo and the window layout finish their queued updates asynchronously.
                QTest::qWait(150);
                QVERIFY(window.grab().save(out + '/' + QLatin1String(QTest::currentDataTag()) + '-' + label + ".png"));
            }
        };

        // Opening either pane without a selection must not show a switch.
        view->clearSelection();
        QTRY_VERIFY(detailsButton->isHidden() && previewButton->isHidden());
        details->hide();
        preview->show();
        QTRY_VERIFY(previewButton->isHidden());
        capture(QStringLiteral("empty-preview"));
        preview->hide();
        details->show();
        QTRY_VERIFY(detailsButton->isHidden());
        capture(QStringLiteral("empty-details"));

        view->selectItems(QRegularExpression(QStringLiteral("^Sample\\.txt$")), true);
        QTRY_COMPARE(view->selectedItemsCount(), 1);
        const auto selected = view->selectedItems().first().url();
        swap(details, preview, detailsButton);
        auto *editor = preview->findChild<QPlainTextEdit *>(QStringLiteral("previewText"));
        QVERIFY(editor);
        QTRY_VERIFY_WITH_TIMEOUT(editor->toPlainText().contains(QStringLiteral("A line of preview text.")), 10000);
        editor->verticalScrollBar()->setValue(editor->verticalScrollBar()->maximum());
        checkButton(previewButton, preview);
        capture(QStringLiteral("preview"));
        swap(preview, details, previewButton);
        QCOMPARE(view->selectedItems().first().url(), selected);
        capture(QStringLiteral("details"));

        // Ribbon commands and shortcuts must remain exclusive after swapping.
        if (auto *ribbonPreview = window.findChild<QToolButton *>(QStringLiteral("show_winixpreview_panel"))) {
            auto *ribbonDetails = window.findChild<QToolButton *>(QStringLiteral("show_information_panel"));
            QVERIFY(ribbonDetails);
            for (int repetition = 0; repetition < 3; ++repetition) {
                QTest::mouseClick(ribbonPreview, Qt::LeftButton);
                QTRY_VERIFY(preview->isVisible() && details->isHidden());
                QVERIFY(ribbonPreview->isChecked() && !ribbonDetails->isChecked());
                QTest::mouseClick(ribbonDetails, Qt::LeftButton);
                QTRY_VERIFY(details->isVisible() && preview->isHidden());
                QVERIFY(ribbonDetails->isChecked() && !ribbonPreview->isChecked());
            }
            window.QWidget::activateWindow();
            // An inactive Wayland window cannot receive shortcuts. The isolated
            // offscreen run always covers this path, as does the Ribbon suite.
            if (QGuiApplication::platformName() != QLatin1String("wayland") || window.isActiveWindow()) {
                QTRY_VERIFY(window.isActiveWindow());
                view->setFocus();
                QTest::keyClick(&window, Qt::Key_F8);
                QTRY_VERIFY(preview->isVisible() && details->isHidden());
                QTest::keyClick(&window, Qt::Key_F11);
                QTRY_VERIFY(details->isVisible() && preview->isHidden());
            }
        }

        // Collapsing file information leaves the separate switch usable.
        for (auto *heading : details->findChildren<QToolButton *>()) {
            if (heading->text() == QLatin1String("File info")) {
                heading->setChecked(false);
                checkButton(detailsButton, details);
                swap(details, preview, detailsButton);
                swap(preview, details, previewButton);
                QVERIFY(!heading->isChecked());
                heading->setChecked(true);
                break;
            }
        }

        view->clearSelection();
        view->selectItems(QRegularExpression(QStringLiteral("^Broken\\.pdf$")), true);
        QTRY_COMPARE(view->selectedItemsCount(), 1);
        QSignalSpy failed(preview->widget(), SIGNAL(previewFailed(QString)));
        swap(details, preview, detailsButton);
        QTRY_VERIFY_WITH_TIMEOUT(!failed.isEmpty(), 10000);
        checkButton(previewButton, preview);
        capture(QStringLiteral("unsupported"));
        swap(preview, details, previewButton);

        view->selectAll();
        swap(details, preview, detailsButton);
        checkButton(previewButton, preview);
        swap(preview, details, previewButton);
        QCOMPARE(view->selectedItemsCount(), 3);
        window.addDockWidget(Qt::LeftDockWidgetArea, details);
        window.resizeDocks({details}, {300}, Qt::Horizontal);
        QTest::qWait(50); // Let the explicitly moved dock reach its new window position.
        swap(details, preview, detailsButton);
        QCOMPARE(window.dockWidgetArea(preview), Qt::LeftDockWidgetArea);
        swap(preview, details, previewButton);

        // Keep the button outside the toolbar's overflow at a narrow width.
        swap(details, preview, detailsButton);
        window.resizeDocks({preview}, {220}, Qt::Horizontal);
        QTRY_VERIFY(preview->width() < 300);
        checkButton(previewButton, preview);
        QVERIFY(previewButton->visibleRegion().contains(previewButton->rect().center()));
        capture(QStringLiteral("narrow"));
        QTest::mouseClick(previewButton, Qt::LeftButton);
        QTRY_VERIFY(details->isVisible() && preview->isHidden());

        view->clearSelection();
        QTRY_VERIFY(detailsButton->isHidden() && previewButton->isHidden());
        // A selected folder counts even though Preview has no previewable URL.
        view->selectItems(QRegularExpression(QStringLiteral("^Folder$")), true);
        QTRY_COMPARE(view->selectedItemsCount(), 1);
        swap(details, preview, detailsButton);
        checkButton(previewButton, preview);
        capture(QStringLiteral("folder-preview"));
        swap(preview, details, previewButton);
        view->clearSelection();
        QTRY_VERIFY(detailsButton->isHidden() && previewButton->isHidden());
        view->selectItems(QRegularExpression(QStringLiteral("^Sample\\.txt$")), true);
        QTRY_VERIFY(!detailsButton->isHidden());
        view->setUrl(QUrl::fromLocalFile(fixture.filePath(QStringLiteral("Folder"))));
        QTRY_COMPARE(view->itemsCount(), 0);
        QTRY_COMPARE(view->selectedItemsCount(), 0);
        QTRY_VERIFY(detailsButton->isHidden() && previewButton->isHidden());
    }
};
QTEST_MAIN(PaneSwitchTest)
#include "paneswitchtest.moc"
