// SPDX-License-Identifier: GPL-2.0-or-later
#include "appidentity.h"
#include "kitemviews/kitemlistcontainer.h"
#include "kitemviews/kitemlistcontroller.h"
#include "kitemviews/kitemlistview.h"
#include "winixexplorermainwindow.h"
#include "winixexplorernewfilemenu.h"
#include "winixexplorerviewcontainer.h"
#include "plugins/explorerexperiencehost.h"
#include "selectionmode/topbar.h"
#include "settings/winixexplorersettingsdialog.h"
#include "views/winixexplorerview.h"
#include "kitemviews/private/kitemlistroleeditor.h"

#include <KActionCollection>
#include <KConfigGroup>
#include <KContextualHelpButton>
#include <KLocalizedString>
#include <KPageWidget>
#include <KPropertiesDialog>
#include <KPageWidgetModel>
#include <KSharedConfig>

#include <QAbstractSpinBox>
#include <QCheckBox>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QGraphicsSceneMouseEvent>
#include <QSignalBlocker>
#include <QSignalSpy>
#include <QMimeData>
#include <QClipboard>
#include <QPointer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QPushButton>
#include <QScopeGuard>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTabWidget>

class ExperienceSettingsTest : public QObject
{
    Q_OBJECT
    const bool m_expected = qEnvironmentVariableIsSet("WINIX_EXPECT_EXPERIENCE_SETTINGS");
    QTemporaryDir m_directory;

    static KConfigGroup group()
    {
        return KConfigGroup(KSharedConfig::openConfig(WinixExplorer::AppIdentity::configFile), QStringLiteral("ExplorerExperience"));
    }
    void show(WinixExplorerMainWindow &window)
    {
        window.openDirectories({QUrl::fromLocalFile(m_directory.path())}, false);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE(window.activeViewContainer()->view()->itemsCount(), 1);
    }
    static WinixExplorerSettingsDialog *open(WinixExplorerMainWindow &window)
    {
        window.actionCollection()->action(QStringLiteral("options_configure"))->trigger();
        auto *dialog = window.findChild<WinixExplorerSettingsDialog *>();
        // The native Trash module initializes asynchronously in this KDE release.
        if (dialog && dialog->trashSettings
            && !QTest::qWaitFor([dialog] { return dialog->trashSettings->widget()->findChild<QAbstractSpinBox *>(); }, 10000)) {
            qFatal("Native Trash settings did not finish loading");
        }
        if (dialog) {
            auto *pages = dialog->findChild<KPageWidget *>();
            auto *model = qobject_cast<KPageWidgetModel *>(pages->model());
            for (int row = 0; row < model->rowCount(); ++row) {
                auto *item = model->item(model->index(row, 0));
                if (item->name() == QLatin1String("Winix")) {
                    dialog->setCurrentPage(item);
                    auto *tabs = item->widget()->findChild<QTabWidget *>(QStringLiteral("winixSettingsTabs"));
                    for (int i = 0; i < tabs->count(); ++i) {
                        if (tabs->tabText(i) == QLatin1String("Experience")) {
                            tabs->setCurrentIndex(i);
                        }
                    }
                }
            }
        }
        return dialog;
    }
    static QCheckBox *option(WinixExplorerSettingsDialog *dialog)
    {
        return dialog->findChild<QCheckBox *>(QStringLiteral("disableSelectionMode"));
    }

    static QCheckBox *propertiesOption(WinixExplorerSettingsDialog *dialog)
    {
        return dialog->findChild<QCheckBox *>(QStringLiteral("altDoubleClickProperties"));
    }

    static QCheckBox *creationOption(WinixExplorerSettingsDialog *dialog)
    {
        return dialog->findChild<QCheckBox *>(QStringLiteral("createItemsWithoutNamingDialog"));
    }

    static QDialog *namingDialog()
    {
        for (auto *widget : QApplication::topLevelWidgets()) {
            if (auto *dialog = qobject_cast<QDialog *>(widget); dialog && dialog->isVisible() && !qobject_cast<WinixExplorerSettingsDialog *>(dialog)) {
                return dialog;
            }
        }
        return nullptr;
    }

    static KItemListRoleEditor *nameEditor(QWidget &window)
    {
        for (auto *editor : window.findChildren<KItemListRoleEditor *>()) {
            if (editor->isVisible()) {
                return editor;
            }
        }
        return nullptr;
    }
    static bool propertiesGesture(WinixExplorerView *view)
    {
        // Hidden tabs discard their clickable item geometry; activate each tab before sending input.
        auto *tabs = view->window()->findChild<WinixExplorerTabWidget *>();
        if (tabs) {
            for (int index = 0; index < tabs->count(); ++index) {
                if (tabs->tabPageAt(index)->isAncestorOf(view)) {
                    tabs->setCurrentIndex(index);
                    break;
                }
            }
        }
        auto *controller = view->findChild<KItemListContainer *>()->controller();
        if (!QTest::qWaitFor([controller] { return !controller->view()->itemContextRect(0).isEmpty(); }, 5000)) {
            qFatal("The fixture item did not acquire clickable geometry");
        }
        // Block the outward activation signal so a disabled gesture never launches a fixture file.
        const QSignalBlocker block(view);
        QSignalSpy properties(controller, &KItemListController::itemPropertiesRequested);
        QGraphicsSceneMouseEvent event(QEvent::GraphicsSceneMouseDoubleClick);
        event.setPos(controller->view()->itemContextRect(0).center());
        event.setButton(Qt::LeftButton);
        event.setButtons(Qt::LeftButton);
        event.setModifiers(Qt::AltModifier);
        controller->processEvent(&event, QTransform());
        for (auto *dialog : view->findChildren<KPropertiesDialog *>()) {
            dialog->reject();
        }
        return properties.count() == 1;
    }

private Q_SLOTS:
    void initTestCase()
    {
        // The runner supplies private XDG paths; Qt's global test paths can be
        // shared by concurrently running variants and persistence subprocesses.
        QStandardPaths::setTestModeEnabled(!qEnvironmentVariableIsSet("WINIX_EXPERIENCE_TEST_PROFILE"));
        QCoreApplication::setApplicationName(WinixExplorer::AppIdentity::name);
        QApplication::setApplicationDisplayName(QStringLiteral("Winix Explorer"));
        KLocalizedString::setApplicationDomain("winixexplorer");
        QVERIFY(m_directory.isValid());
        QFile file(m_directory.filePath(QStringLiteral("example.txt")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("example"), 7);
    }
    void init()
    {
        if (!qEnvironmentVariableIsSet("WINIX_EXPERIENCE_RESTART")) {
            auto settings = group();
            settings.deleteEntry("DisableSelectionMode");
            settings.deleteEntry("AltDoubleClickProperties");
            settings.deleteEntry("CreateItemsWithoutNamingDialog");
            QVERIFY(settings.sync());
        }
    }
    void pageAndHelp_data()
    {
        QTest::addColumn<bool>("rtl");
        QTest::addColumn<bool>("dark");
        QTest::newRow("light-ltr") << false << false;
        QTest::newRow("light-rtl") << true << false;
        QTest::newRow("dark-ltr") << false << true;
        QTest::newRow("dark-rtl") << true << true;
    }
    void pageAndHelp()
    {
        QFETCH(bool, rtl);
        QFETCH(bool, dark);
        const auto oldDirection = QApplication::layoutDirection();
        const auto oldPalette = QApplication::palette();
        const auto oldIconTheme = QIcon::themeName();
        const auto restore = qScopeGuard([&] {
            QApplication::setLayoutDirection(oldDirection);
            QApplication::setPalette(oldPalette);
            QIcon::setThemeName(oldIconTheme);
        });
        if (dark) {
            auto palette = oldPalette;
            palette.setColor(QPalette::Window, QColor("#202020"));
            palette.setColor(QPalette::WindowText, QColor("#eeeeee"));
            palette.setColor(QPalette::Base, QColor("#161616"));
            palette.setColor(QPalette::Text, QColor("#eeeeee"));
            palette.setColor(QPalette::Button, QColor("#383838"));
            palette.setColor(QPalette::ButtonText, QColor("#eeeeee"));
            QApplication::setPalette(palette);

        }
        QIcon::setThemeName(dark ? QStringLiteral("breeze-dark") : QStringLiteral("breeze"));
        QApplication::setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        WinixExplorerMainWindow window;
        show(window);
        QPointer<WinixExplorerSettingsDialog> dialog = open(window);
        QVERIFY(dialog);
        QCOMPARE(bool(option(dialog)), m_expected);
        if (m_expected) {
            QCOMPARE(dialog->currentPage()->name(), QStringLiteral("Winix"));
            auto *tabs = dialog->findChild<QTabWidget *>(QStringLiteral("winixSettingsTabs"));
            QVERIFY(tabs);
            QCOMPARE(tabs->tabText(tabs->currentIndex()), QStringLiteral("Experience"));
            QVERIFY(!dialog->currentPage()->icon().pixmap(32).isNull());
            QVERIFY(option(dialog)->isChecked());
            QCOMPARE(option(dialog)->text(), QStringLiteral("Disable Selection Mode"));
            QVERIFY(propertiesOption(dialog) && propertiesOption(dialog)->isChecked());
            QVERIFY(creationOption(dialog) && creationOption(dialog)->isChecked());
            QCOMPARE(creationOption(dialog)->text(), QStringLiteral("Create new items without a naming dialog"));
            auto *creationHelp = dialog->findChild<KContextualHelpButton *>(QStringLiteral("createItemsWithoutNamingDialogHelp"));
            QVERIFY(creationHelp && creationHelp->isVisible() && !creationHelp->icon().isNull());
            QVERIFY(creationHelp->contextualHelpText().contains(QStringLiteral("usual naming dialog")));
            QVERIFY(!creationHelp->accessibleName().isEmpty());
            QCOMPARE(propertiesOption(dialog)->text(), QStringLiteral("Open Properties with Alt + double-click"));
            auto *propertiesHelp = dialog->findChild<KContextualHelpButton *>(QStringLiteral("altDoubleClickPropertiesHelp"));
            QVERIFY(propertiesHelp && propertiesHelp->isVisible() && !propertiesHelp->icon().isNull());
            QVERIFY(propertiesHelp->contextualHelpText().contains(QStringLiteral("first Alt-click")));
            QVERIFY(!propertiesHelp->accessibleName().isEmpty());
            auto *help = dialog->findChild<KContextualHelpButton *>(QStringLiteral("disableSelectionModeHelp"));
            QVERIFY(help && help->isVisible());
            QVERIFY(!help->icon().isNull());
            QVERIFY(help->contextualHelpText().contains(QStringLiteral("above and below")));
            QVERIFY(!help->accessibleName().isEmpty());
            QVERIFY(!dialog->button(QDialogButtonBox::Apply)->isEnabled());
            const auto shots = qEnvironmentVariable("WINIX_EXPERIENCE_SHOTS");
            if (!shots.isEmpty()) {
                QVERIFY(QDir().mkpath(shots));
                dialog->resize(820, 540);
                QTest::qWait(30);
                QVERIFY(dialog->grab().save(shots + (dark ? QStringLiteral("/dark") : QStringLiteral("/light"))
                                           + (rtl ? QStringLiteral("-rtl.png") : QStringLiteral("-ltr.png"))));
            }
        }
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
    }
    void applyCancelDefaultsAndLiveViews()
    {
        if (!m_expected) { QSKIP("Experience settings provider is absent."); }
        WinixExplorerMainWindow window;
        show(window);
        auto *container = window.activeViewContainer();
        QPointer<WinixExplorerSettingsDialog> dialog = open(window);
        QVERIFY(option(dialog)->isChecked());
        QVERIFY(!WinixExplorer::ExplorerExperience::allowsSelectionMode());
        option(dialog)->setChecked(false);
        QVERIFY(dialog->button(QDialogButtonBox::Apply)->isEnabled());
        QVERIFY(!WinixExplorer::ExplorerExperience::allowsSelectionMode());
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(!WinixExplorer::ExplorerExperience::allowsSelectionMode());

        dialog = open(window);
        QVERIFY(option(dialog)->isChecked());
        option(dialog)->setChecked(false);
        dialog->button(QDialogButtonBox::Apply)->click();
        QVERIFY(dialog && dialog->isVisible());
        QVERIFY(!group().readEntry("DisableSelectionMode", true));
        QVERIFY(WinixExplorer::ExplorerExperience::allowsSelectionMode());
        QVERIFY(window.actionCollection()->action(QStringLiteral("edit_copy"))->isEnabled());
        QVERIFY(window.actionCollection()->action(QStringLiteral("toggle_selection_mode"))->isVisible());
        QVERIFY(!dialog->button(QDialogButtonBox::Apply)->isEnabled());
        // Reopening in another process reads the saved unchecked choice.
        QProcess restarted;
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("WINIX_EXPERIENCE_RESTART"), QStringLiteral("1"));
        restarted.setProcessEnvironment(env);
        restarted.start(QCoreApplication::applicationFilePath(), {QStringLiteral("savedPreference")});
        QVERIFY(restarted.waitForFinished(20000));
        QVERIFY2(restarted.exitCode() == 0, restarted.readAllStandardOutput().constData());
        dialog->button(QDialogButtonBox::RestoreDefaults)->click();
        QVERIFY(option(dialog)->isChecked());
        QVERIFY(WinixExplorer::ExplorerExperience::allowsSelectionMode());
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(WinixExplorer::ExplorerExperience::allowsSelectionMode());

        // Disable while the mode exists in split panes, a background tab and another window.
        window.actionCollection()->action(QStringLiteral("split_view"))->trigger();
        window.openNewTab(QUrl::fromLocalFile(m_directory.path()));
        WinixExplorerMainWindow other;
        show(other);
        for (auto *target : {&window, &other}) {
            for (auto *view : target->findChildren<WinixExplorerViewContainer *>()) {
                view->setSelectionModeEnabled(true, target->actionCollection(), SelectionMode::BottomBar::RenameContents);
                QVERIFY(view->isSelectionModeEnabled());
            }
        }
        // A paste bar can remain visible after the selection-mode controller exits.
        auto *mime = new QMimeData;
        mime->setUrls({QUrl::fromLocalFile(m_directory.filePath(QStringLiteral("example.txt")))});
        QApplication::clipboard()->setMimeData(mime);
        container->setSelectionModeEnabled(true, window.actionCollection(), SelectionMode::BottomBar::PasteContents);
        container->setSelectionModeEnabled(false);
        dialog = open(window);
        dialog->button(QDialogButtonBox::RestoreDefaults)->click();
        QVERIFY(option(dialog)->isChecked());
        dialog->button(QDialogButtonBox::Ok)->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(group().readEntry("DisableSelectionMode", false));
        for (auto *target : {&window, &other}) {
            QTRY_VERIFY(!target->actionCollection()->action(QStringLiteral("toggle_selection_mode"))->isVisible());
            for (auto *view : target->findChildren<WinixExplorerViewContainer *>()) {
                QTRY_VERIFY(!view->isSelectionModeEnabled());
                for (auto *bar : view->findChildren<SelectionMode::BottomBar *>()) { QTRY_VERIFY(!bar->isVisible()); }
                for (auto *bar : view->findChildren<SelectionMode::TopBar *>()) { QTRY_VERIFY(!bar->isVisible()); }
            }
        }
        container->setSelectionModeEnabled(true, window.actionCollection());
        QVERIFY(!container->isSelectionModeEnabled());
    }
    void savedPreference()
    {
        if (!qEnvironmentVariableIsSet("WINIX_EXPERIENCE_RESTART")) { QSKIP("Persistence subprocess only."); }
        QVERIFY(!group().readEntry("DisableSelectionMode", true));
        QVERIFY(WinixExplorer::ExplorerExperience::allowsSelectionMode());
        WinixExplorerMainWindow window;
        show(window);
        QPointer<WinixExplorerSettingsDialog> dialog = open(window);
        QVERIFY(option(dialog) && !option(dialog)->isChecked());
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
    }
    void altPropertiesApplyCancelDefaultsAndLiveViews()
    {
        if (!m_expected) { QSKIP("Experience settings provider is absent."); }
        WinixExplorerMainWindow window;
        show(window);
        window.actionCollection()->action(QStringLiteral("split_view"))->trigger();
        // Finish split-pane loading/layout before the tab becomes hidden.
        for (auto *container : window.findChildren<WinixExplorerViewContainer *>()) {
            QTRY_COMPARE(container->view()->itemsCount(), 1);
            QTRY_VERIFY(!container->view()->findChild<KItemListContainer *>()->controller()->view()->itemContextRect(0).isEmpty());
        }
        window.openNewTab(QUrl::fromLocalFile(m_directory.path()));
        WinixExplorerMainWindow other;
        show(other);
        QList<WinixExplorerView *> views;
        for (auto *target : {&window, &other}) {
            for (auto *container : target->findChildren<WinixExplorerViewContainer *>()) {
                auto *view = container->view();
                QTRY_COMPARE(view->itemsCount(), 1);
                views.append(view);
                QVERIFY(propertiesGesture(view));
            }
        }
        QVERIFY(views.size() >= 4);
        QPointer<WinixExplorerSettingsDialog> dialog = open(window);
        QVERIFY(propertiesOption(dialog)->isChecked());
        propertiesOption(dialog)->setChecked(false);
        QVERIFY(dialog->button(QDialogButtonBox::Apply)->isEnabled());
        QVERIFY(WinixExplorer::ExplorerExperience::usesAltDoubleClickForProperties());
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(!group().hasKey("AltDoubleClickProperties"));
        dialog = open(window);
        propertiesOption(dialog)->setChecked(false);
        dialog->button(QDialogButtonBox::Apply)->click();
        QVERIFY(dialog && dialog->isVisible());
        QVERIFY(!group().readEntry("AltDoubleClickProperties", true));
        QVERIFY(!WinixExplorer::ExplorerExperience::usesAltDoubleClickForProperties());
        QVERIFY(!dialog->button(QDialogButtonBox::Apply)->isEnabled());
        for (auto *view : views) { QTRY_VERIFY(!propertiesGesture(view)); }
        QVERIFY(group().readEntry("DisableSelectionMode", true));

        QProcess restarted;
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("WINIX_EXPERIENCE_RESTART"), QStringLiteral("1"));
        restarted.setProcessEnvironment(env);
        restarted.start(QCoreApplication::applicationFilePath(), {QStringLiteral("savedAltPreference")});
        QVERIFY(restarted.waitForFinished(20000));
        QVERIFY2(restarted.exitCode() == 0, restarted.readAllStandardOutput().constData());
        dialog->button(QDialogButtonBox::RestoreDefaults)->click();
        QVERIFY(propertiesOption(dialog)->isChecked());
        QVERIFY(!WinixExplorer::ExplorerExperience::usesAltDoubleClickForProperties());
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(!WinixExplorer::ExplorerExperience::usesAltDoubleClickForProperties());
        dialog = open(window);
        dialog->button(QDialogButtonBox::RestoreDefaults)->click();
        dialog->button(QDialogButtonBox::Ok)->click();
        QTRY_VERIFY(dialog.isNull());
        for (auto *view : views) { QTRY_VERIFY(propertiesGesture(view)); }
        QVERIFY(group().readEntry("AltDoubleClickProperties", false));
    }
    void savedAltPreference()
    {
        if (!qEnvironmentVariableIsSet("WINIX_EXPERIENCE_RESTART")) { QSKIP("Persistence subprocess only."); }
        QVERIFY(!group().readEntry("AltDoubleClickProperties", true));
        QVERIFY(!WinixExplorer::ExplorerExperience::usesAltDoubleClickForProperties());
        WinixExplorerMainWindow window;
        show(window);
        QPointer<WinixExplorerSettingsDialog> dialog = open(window);
        QVERIFY(propertiesOption(dialog) && !propertiesOption(dialog)->isChecked());
        QVERIFY(!propertiesGesture(window.activeViewContainer()->view()));
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
    }
    void independentOptionsPreserveExternalChanges()
    {
        if (!m_expected) { QSKIP("Experience settings provider is absent."); }
        WinixExplorerMainWindow window;
        show(window);
        QPointer<WinixExplorerSettingsDialog> dialog = open(window);
        // Applying one option must not rewrite an untouched option changed externally.
        auto settings = group();
        settings.writeEntry("DisableSelectionMode", false, KConfig::Notify);
        settings.writeEntry("CreateItemsWithoutNamingDialog", false, KConfig::Notify);
        QVERIFY(settings.sync());
        propertiesOption(dialog)->setChecked(false);
        dialog->button(QDialogButtonBox::Apply)->click();
        QVERIFY(!group().readEntry("DisableSelectionMode", true));
        QVERIFY(!group().readEntry("AltDoubleClickProperties", true));
        QVERIFY(!group().readEntry("CreateItemsWithoutNamingDialog", true));
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
        dialog = open(window);
        settings.writeEntry("AltDoubleClickProperties", true, KConfig::Notify);
        QVERIFY(settings.sync());
        option(dialog)->setChecked(true);
        dialog->button(QDialogButtonBox::Ok)->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(group().readEntry("DisableSelectionMode", false));
        QVERIFY(group().readEntry("AltDoubleClickProperties", false));
    }
    void saveFailureKeepsDialogOpen()
    {
        if (!m_expected) { QSKIP("Experience settings provider is absent."); }
        WinixExplorerMainWindow window;
        show(window);
        QPointer<WinixExplorerSettingsDialog> dialog = open(window);
        auto settings = group();
        settings.writeEntry("DisableSelectionMode", true);
        QVERIFY(settings.sync());
        const auto path = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + QLatin1Char('/') + settings.config()->name();
        const auto permissions = QFile::permissions(path);
        const auto restore = qScopeGuard([&] { QFile::setPermissions(path, permissions); });
        QVERIFY(QFile::setPermissions(path, QFile::ReadOwner | QFile::ReadGroup | QFile::ReadOther));
        option(dialog)->setChecked(false);
        propertiesOption(dialog)->setChecked(false);
        creationOption(dialog)->setChecked(false);
        dialog->findChild<QTabWidget *>(QStringLiteral("winixSettingsTabs"))->setCurrentIndex(0);
        dialog->button(QDialogButtonBox::Ok)->click();
        QVERIFY(dialog && dialog->isVisible());
        QCOMPARE(dialog->currentPage()->name(), QStringLiteral("Winix"));
        auto *tabs = dialog->findChild<QTabWidget *>(QStringLiteral("winixSettingsTabs"));
        QVERIFY(tabs);
        QCOMPARE(tabs->tabText(tabs->currentIndex()), QStringLiteral("Experience"));
        auto *error = dialog->findChild<QLabel *>(QStringLiteral("experienceSettingsError"));
        QVERIFY(error && error->isVisible());
        QVERIFY(!WinixExplorer::ExplorerExperience::allowsSelectionMode());
        QVERIFY(WinixExplorer::ExplorerExperience::usesAltDoubleClickForProperties());
        QVERIFY(WinixExplorer::ExplorerExperience::usesInlineNewItemNaming());
        QVERIFY(QFile::setPermissions(path, permissions));
        dialog->button(QDialogButtonBox::Ok)->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(WinixExplorer::ExplorerExperience::allowsSelectionMode());
        QVERIFY(!WinixExplorer::ExplorerExperience::usesAltDoubleClickForProperties());
        QVERIFY(!WinixExplorer::ExplorerExperience::usesInlineNewItemNaming());
    }

    void creationNamingApplyCancelDefaultsAndLiveWindows()
    {
        if (!m_expected) { QSKIP("Experience settings provider is absent."); }
        const auto cleanup = qScopeGuard([this] {
            QFile::remove(m_directory.filePath(QStringLiteral("New Text Document.txt")));
            QDir(m_directory.path()).rmdir(QStringLiteral("New folder"));
        });
        WinixExplorerMainWindow window;
        show(window);
        WinixExplorerMainWindow other;
        show(other);
        QPointer<WinixExplorerSettingsDialog> dialog = open(window);
        QVERIFY(creationOption(dialog)->isChecked());
        QVERIFY(WinixExplorer::ExplorerExperience::usesInlineNewItemNaming());
        creationOption(dialog)->setChecked(false);
        QVERIFY(dialog->button(QDialogButtonBox::Apply)->isEnabled());
        QVERIFY(WinixExplorer::ExplorerExperience::usesInlineNewItemNaming());
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(!group().hasKey("CreateItemsWithoutNamingDialog"));

        dialog = open(window);
        creationOption(dialog)->setChecked(false);
        dialog->button(QDialogButtonBox::Apply)->click();
        QVERIFY(dialog && dialog->isVisible());
        QVERIFY(!dialog->button(QDialogButtonBox::Apply)->isEnabled());
        QVERIFY(!WinixExplorer::ExplorerExperience::usesInlineNewItemNaming());
        QVERIFY(!group().readEntry("CreateItemsWithoutNamingDialog", true));
        // Applying this option preserves the other enabled defaults.
        QVERIFY(!WinixExplorer::ExplorerExperience::allowsSelectionMode());
        QVERIFY(WinixExplorer::ExplorerExperience::usesAltDoubleClickForProperties());

        QProcess restarted;
        auto environment = QProcessEnvironment::systemEnvironment();
        environment.insert(QStringLiteral("WINIX_EXPERIENCE_RESTART"), QStringLiteral("1"));
        restarted.setProcessEnvironment(environment);
        restarted.start(QCoreApplication::applicationFilePath(), {QStringLiteral("savedCreationNamingPreference")});
        QVERIFY(restarted.waitForFinished(20000));
        QVERIFY2(restarted.exitCode() == 0, restarted.readAllStandardOutput().constData());
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());

        // Existing menus in both windows immediately regain native name dialogs.
        for (auto *target : {&window, &other}) {
            QVERIFY(QMetaObject::invokeMethod(target, "updateNewMenu", Qt::DirectConnection));
            auto *menu = target->newFileMenu();
            QSignalSpy folders(menu, &WinixExplorerNewFileMenu::directoryCreated);
            QSignalSpy files(menu, &WinixExplorerNewFileMenu::fileCreated);
            menu->createDirectory();
            QTRY_VERIFY(namingDialog());
            QVERIFY(!nameEditor(*target));
            QPointer<QDialog> prompt = namingDialog();
            prompt->reject();
            QTRY_VERIFY(prompt.isNull());
            menu->createFile();
            QTRY_VERIFY(namingDialog());
            QVERIFY(!nameEditor(*target));
            prompt = namingDialog();
            prompt->reject();
            QTRY_VERIFY(prompt.isNull());
            QCOMPARE(folders.count(), 0);
            QCOMPARE(files.count(), 0);
            // Optional Office providers also receive the fallback decision.
            QVERIFY(!menu->createFileFromTemplate(QStringLiteral(":/test.docx"), QStringLiteral("New Word Document.docx")));
        }

        dialog = open(window);
        QVERIFY(!creationOption(dialog)->isChecked());
        dialog->button(QDialogButtonBox::RestoreDefaults)->click();
        QVERIFY(creationOption(dialog)->isChecked());
        QVERIFY(!WinixExplorer::ExplorerExperience::usesInlineNewItemNaming());
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(!WinixExplorer::ExplorerExperience::usesInlineNewItemNaming());
        dialog = open(window);
        dialog->button(QDialogButtonBox::RestoreDefaults)->click();
        dialog->button(QDialogButtonBox::Ok)->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(WinixExplorer::ExplorerExperience::usesInlineNewItemNaming());

        // Reuse the already-open second window to verify real creation after OK.
        auto *menu = other.newFileMenu();
        QSignalSpy folders(menu, &WinixExplorerNewFileMenu::directoryCreated);
        menu->createDirectory();
        QTRY_COMPARE(folders.count(), 1);
        QTRY_VERIFY(nameEditor(other));
        QVERIFY(!namingDialog());
        QCOMPARE(folders.first().first().toUrl().fileName(), QStringLiteral("New folder"));
        QTest::keyClick(nameEditor(other), Qt::Key_Escape);
        QTRY_VERIFY(!nameEditor(other));
        QSignalSpy files(menu, &WinixExplorerNewFileMenu::fileCreated);
        QSignalSpy creationErrors(menu, &WinixExplorerNewFileMenu::errorMessage);
        QSignalSpy creationRejected(menu, &WinixExplorerNewFileMenu::fileCreationRejected);
        menu->createFile();
        QTRY_VERIFY(!files.isEmpty() || !creationErrors.isEmpty() || !creationRejected.isEmpty());
        QVERIFY2(files.count() == 1, qPrintable(creationErrors.isEmpty()
                     ? QStringLiteral("File creation was rejected without an error message")
                     : creationErrors.first().first().toString()));
        QTRY_VERIFY(nameEditor(other));
        QCOMPARE(files.first().first().toUrl().fileName(), QStringLiteral("New Text Document.txt"));
        QCOMPARE(nameEditor(other)->textCursor().selectedText(), QStringLiteral("New Text Document"));
        QTest::keyClick(nameEditor(other), Qt::Key_Escape);
        QTRY_VERIFY(!nameEditor(other));
    }

    void savedCreationNamingPreference()
    {
        if (!qEnvironmentVariableIsSet("WINIX_EXPERIENCE_RESTART")) { QSKIP("Persistence subprocess only."); }
        QVERIFY(!group().readEntry("CreateItemsWithoutNamingDialog", true));
        QVERIFY(!WinixExplorer::ExplorerExperience::usesInlineNewItemNaming());
        WinixExplorerMainWindow window;
        show(window);
        QPointer<WinixExplorerSettingsDialog> dialog = open(window);
        QVERIFY(creationOption(dialog) && !creationOption(dialog)->isChecked());
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
    }
};

QTEST_MAIN(ExperienceSettingsTest)
#include "experiencesettingstest.moc"
