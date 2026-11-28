// SPDX-License-Identifier: GPL-2.0-or-later
#include "appidentity.h"
#include "winixexplorermainwindow.h"
#include "winixexplorertabwidget.h"
#include "winixexplorerviewcontainer.h"
#include "kitemviews/kfileitemlistwidget.h"
#include "kitemviews/kitemlistcontainer.h"
#include "plugins/explorerexperiencehost.h"
#include "settings/winixexplorersettingsdialog.h"
#include "views/winixexplorerview.h"
#include "views/zoomlevelinfo.h"

#include <KActionCollection>
#include <KConfigGroup>
#include <KContextualHelpButton>
#include <KLocalizedString>
#include <KPageWidget>
#include <KPageWidgetModel>
#include <KSharedConfig>

#include <QAbstractSpinBox>
#include <QCheckBox>
#include <QDir>
#include <QFile>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QLabel>
#include <QPainter>
#include <QPointer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QPushButton>
#include <QScopeGuard>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTabWidget>

class IconSelectionSettingsTest : public QObject
{
    Q_OBJECT
    const bool m_expected = qEnvironmentVariableIsSet("WINIX_EXPECT_ICON_SELECTION_SETTINGS");
    QTemporaryDir m_directory;

    static KConfigGroup group()
    {
        return KConfigGroup(KSharedConfig::openConfig(WinixExplorer::AppIdentity::configFile), QStringLiteral("ExplorerExperience"));
    }
    void show(WinixExplorerMainWindow &window)
    {
        window.openDirectories({QUrl::fromLocalFile(m_directory.path())}, false);
        window.resize(1100, 700);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE(window.activeViewContainer()->view()->itemsCount(), 2);
    }
    static WinixExplorerSettingsDialog *open(WinixExplorerMainWindow &window)
    {
        window.actionCollection()->action(QStringLiteral("options_configure"))->trigger();
        auto *dialog = window.findChild<WinixExplorerSettingsDialog *>();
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
        return dialog->findChild<QCheckBox *>(QStringLiteral("fullIconSelection"));
    }
    struct Probe {
        QPointer<KFileItemListWidget> item;
        QPointer<QGraphicsView> graphics;
    };
    static QImage draw(const Probe &probe)
    {
        QImage image(probe.item->size().toSize(), QImage::Format_ARGB32_Premultiplied);
        image.fill(probe.item->styleOption().palette.color(QPalette::Base));
        QPainter painter(&image);
        probe.item->paint(&painter, nullptr, probe.graphics->viewport());
        return image;
    }
    static bool matches(const Probe &probe, bool full)
    {
        if (!probe.item || !probe.graphics || probe.item->iconRect().isEmpty() || !probe.item->isSelected()) {
            return false;
        }
        const bool fullRect = full || probe.item->styleOption().itemCheckBoxes;
        if (probe.item->selectionRect() != (fullRect ? probe.item->rect() : probe.item->textRect())) {
            return false;
        }
        const auto image = draw(probe);
        const QPoint center = probe.item->iconRect().center().toPoint();
        const QPoint margin(2, center.y());
        const bool originalIcon = image.pixelColor(center) == QColor(211, 143, 37);
        const bool highlightedMargin = image.pixelColor(margin) != probe.item->styleOption().palette.color(QPalette::Base);
        return originalIcon == full && highlightedMargin == fullRect;
    }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(!qEnvironmentVariableIsSet("WINIX_ICON_SELECTION_TEST_PROFILE"));
        QCoreApplication::setApplicationName(WinixExplorer::AppIdentity::name);
        KLocalizedString::setApplicationDomain("winixexplorer");
        QVERIFY(m_directory.isValid());
        QVERIFY(QDir(m_directory.path()).mkdir(QStringLiteral("Folder with a long name مجلد تجريبي")));
        QImage preview(64, 64, QImage::Format_RGB32);
        preview.fill(QColor(211, 143, 37));
        QVERIFY(preview.save(m_directory.filePath(QStringLiteral("Selected picture with a long name ملف تجريبي.png"))));
    }
    void init()
    {
        if (!qEnvironmentVariableIsSet("WINIX_ICON_SELECTION_SETTINGS_PROBE")) {
            auto settings = group();
            settings.deleteEntry("FullIconSelection");
            QVERIFY(settings.sync());
        }
    }
    void pageAndHelp_data()
    {
        QTest::addColumn<bool>("rtl");
        QTest::newRow("ltr") << false;
        QTest::newRow("rtl") << true;
    }
    void pageAndHelp()
    {
        QFETCH(bool, rtl);
        const auto oldDirection = QApplication::layoutDirection();
        const auto restore = qScopeGuard([&] { QApplication::setLayoutDirection(oldDirection); });
        QApplication::setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        WinixExplorerMainWindow window;
        show(window);
        QPointer<WinixExplorerSettingsDialog> dialog = open(window);
        QVERIFY(dialog);
        QCOMPARE(bool(option(dialog)), m_expected);
        if (m_expected) {
            QVERIFY(option(dialog)->isChecked());
            QCOMPARE(option(dialog)->text(), QStringLiteral("Full item selection background"));
            QVERIFY(WinixExplorer::ExplorerExperience::usesFullIconSelection());
            auto *help = dialog->findChild<KContextualHelpButton *>(QStringLiteral("fullIconSelectionHelp"));
            QVERIFY(help && help->isVisible() && !help->icon().isNull());
            QVERIFY(help->contextualHelpText().contains(QStringLiteral("Extra large")));
            QVERIFY(help->contextualHelpText().contains(QStringLiteral("icon tint")));
            QVERIFY(!help->accessibleName().isEmpty());
            QVERIFY(!dialog->button(QDialogButtonBox::Apply)->isEnabled());
            const auto shots = qEnvironmentVariable("WINIX_ICON_SELECTION_SETTINGS_SHOTS");
            if (!shots.isEmpty()) {
                QVERIFY(QDir().mkpath(shots));
                dialog->resize(850, 560);
                QVERIFY(dialog->grab().save(shots + (rtl ? QStringLiteral("/settings-rtl.png") : QStringLiteral("/settings-ltr.png"))));
            }
        }
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
    }
    void applyCancelDefaultsAndPersistence()
    {
        if (!m_expected) { QSKIP("New Experience option is absent."); }
        auto settings = group();
        settings.writeEntry("DisableSelectionMode", true);
        settings.writeEntry("AltDoubleClickProperties", false);
        QVERIFY(settings.sync());
        WinixExplorerMainWindow window;
        show(window);
        QPointer<WinixExplorerSettingsDialog> dialog = open(window);
        QVERIFY(option(dialog) && option(dialog)->isChecked());
        option(dialog)->setChecked(false);
        QVERIFY(dialog->button(QDialogButtonBox::Apply)->isEnabled());
        QVERIFY(WinixExplorer::ExplorerExperience::usesFullIconSelection());
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(!group().hasKey("FullIconSelection"));
        QVERIFY(WinixExplorer::ExplorerExperience::usesFullIconSelection());

        dialog = open(window);
        option(dialog)->setChecked(false);
        dialog->button(QDialogButtonBox::Apply)->click();
        QVERIFY(dialog && dialog->isVisible());
        QVERIFY(!group().readEntry("FullIconSelection", true));
        QVERIFY(!WinixExplorer::ExplorerExperience::usesFullIconSelection());
        QVERIFY(group().readEntry("DisableSelectionMode", false));
        QVERIFY(!group().readEntry("AltDoubleClickProperties", true));
        QVERIFY(!dialog->button(QDialogButtonBox::Apply)->isEnabled());
        QProcess restarted;
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("WINIX_ICON_SELECTION_SETTINGS_PROBE"), QStringLiteral("1"));
        restarted.setProcessEnvironment(env);
        restarted.start(QCoreApplication::applicationFilePath(), {QStringLiteral("savedPreference")});
        QVERIFY(restarted.waitForFinished(25000));
        QVERIFY2(restarted.exitCode() == 0, restarted.readAllStandardOutput().constData());

        dialog->button(QDialogButtonBox::RestoreDefaults)->click();
        QVERIFY(option(dialog)->isChecked());
        QVERIFY(!WinixExplorer::ExplorerExperience::usesFullIconSelection());
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(!WinixExplorer::ExplorerExperience::usesFullIconSelection());
        dialog = open(window);
        QVERIFY(!option(dialog)->isChecked());
        dialog->button(QDialogButtonBox::RestoreDefaults)->click();
        dialog->button(QDialogButtonBox::Ok)->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(WinixExplorer::ExplorerExperience::usesFullIconSelection());
    }
    void savedPreference()
    {
        if (!qEnvironmentVariableIsSet("WINIX_ICON_SELECTION_SETTINGS_PROBE")) { QSKIP("Persistence subprocess only."); }
        QVERIFY(!group().readEntry("FullIconSelection", true));
        QVERIFY(!WinixExplorer::ExplorerExperience::usesFullIconSelection());
        WinixExplorerMainWindow window;
        show(window);
        QPointer<WinixExplorerSettingsDialog> dialog = open(window);
        QVERIFY(option(dialog) && !option(dialog)->isChecked());
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
    }
    void liveSelectedAndHoveredViews()
    {
        if (!m_expected) { QSKIP("New Experience option is absent."); }
        WinixExplorerMainWindow window;
        show(window);
        window.actionCollection()->action(QStringLiteral("split_view"))->trigger();
        window.openNewTab(QUrl::fromLocalFile(m_directory.path()));
        WinixExplorerMainWindow other;
        show(other);
        QList<Probe> probes;
        const QList<int> sizes{16, 48, 96, 256};
        for (auto *target : {&window, &other}) {
            auto *tabs = target->findChild<WinixExplorerTabWidget *>();
            QVERIFY(tabs);
            for (int tab = 0; tab < tabs->count(); ++tab) {
                tabs->activateTab(tab);
                for (auto *view : tabs->tabPageAt(tab)->findChildren<WinixExplorerView *>()) {
                    QTRY_COMPARE(view->itemsCount(), 2);
                    view->setViewMode(WinixExplorerView::IconsView);
                    view->setPreviewsShown(true);
                    view->setZoomLevel(ZoomLevelInfo::zoomLevelForIconSize(QSize(sizes[probes.size() % 4], sizes[probes.size() % 4])));
                    view->selectAll();
                    auto *container = view->findChild<KItemListContainer *>();
                    QVERIFY(container);
                    auto *graphics = container->findChild<QGraphicsView *>();
                    QVERIFY(graphics);
                    const auto findItem = [&]() -> KFileItemListWidget * {
                        for (auto *graphicsItem : graphics->scene()->items()) {
                            if (auto *item = dynamic_cast<KFileItemListWidget *>(graphicsItem); item && item->index() == 1) { return item; }
                        }
                        return nullptr;
                    };
                    QTRY_VERIFY(findItem());
                    auto *item = findItem();
                    QTRY_VERIFY(!item->iconRect().isEmpty());
                    item->setHovered(probes.size() % 2 == 0);
                    probes.append({item, graphics});
                }
            }
        }
        QVERIFY(probes.size() >= 4);
        QTest::qWait(220);
        for (const auto &probe : probes) { QTRY_VERIFY(matches(probe, true)); }
        QPointer<WinixExplorerSettingsDialog> dialog = open(window);
        QVERIFY(option(dialog));
        for (bool enabled : {false, true, false, true}) {
            option(dialog)->setChecked(enabled);
            dialog->button(QDialogButtonBox::Apply)->click();
            QCOMPARE(WinixExplorer::ExplorerExperience::usesFullIconSelection(), enabled);
            for (const auto &probe : probes) {
                const bool updated = QTest::qWaitFor([&] { return matches(probe, enabled); }, 5000);
                if (!updated && probe.item && probe.graphics) {
                    const auto image = draw(probe);
                    const auto center = probe.item->iconRect().center().toPoint();
                    qWarning() << "Selection style" << enabled << "selected" << probe.item->isSelected() << "hovered" << probe.item->isHovered()
                               << "checkboxes" << probe.item->styleOption().itemCheckBoxes
                               << "rect" << probe.item->selectionRect() << "text" << probe.item->textRect() << "icon" << probe.item->iconRect()
                               << "center" << image.pixelColor(center) << "margin" << image.pixelColor(2, center.y())
                               << "base" << probe.item->styleOption().palette.color(QPalette::Base);
                }
                QVERIFY(updated);
            }
        }
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
    }
    void saveFailureKeepsChoiceAndDialog()
    {
        if (!m_expected) { QSKIP("New Experience option is absent."); }
        auto settings = group();
        settings.writeEntry("FullIconSelection", true);
        QVERIFY(settings.sync());
        WinixExplorerMainWindow window;
        show(window);
        QPointer<WinixExplorerSettingsDialog> dialog = open(window);
        QVERIFY(option(dialog));
        const auto path = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + QLatin1Char('/') + settings.config()->name();
        const auto permissions = QFile::permissions(path);
        const auto restore = qScopeGuard([&] { QFile::setPermissions(path, permissions); });
        QVERIFY(QFile::setPermissions(path, QFile::ReadOwner | QFile::ReadGroup | QFile::ReadOther));
        option(dialog)->setChecked(false);
        dialog->button(QDialogButtonBox::Ok)->click();
        QVERIFY(dialog && dialog->isVisible());
        auto *error = dialog->findChild<QLabel *>(QStringLiteral("experienceSettingsError"));
        QVERIFY(error && error->isVisible());
        QVERIFY(WinixExplorer::ExplorerExperience::usesFullIconSelection());
        QVERIFY(QFile::setPermissions(path, permissions));
        dialog->button(QDialogButtonBox::Ok)->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(!WinixExplorer::ExplorerExperience::usesFullIconSelection());
    }
};

QTEST_MAIN(IconSelectionSettingsTest)
#include "iconselectionsettingstest.moc"
