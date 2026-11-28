// SPDX-License-Identifier: GPL-3.0-or-later
#include "winixexplorermainwindow.h"
#include "settings/winixexplorersettingsdialog.h"
#include <KActionCollection>
#include <KLocalizedString>
#include <KPageWidget>
#include <KPageWidgetModel>
#include <QAction>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QPointer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QPushButton>
#include <QScopeGuard>
#include <QSettings>
#include <QSlider>
#include <QTemporaryDir>
#include <QTest>
#include <QTabWidget>

using namespace Qt::StringLiterals;

class SettingsIntegrationTest : public QObject
{
    Q_OBJECT
    static QSettings storage()
    {
        return QSettings(QSettings::IniFormat, QSettings::UserScope, u"Winix"_s, u"Preview"_s);
    }
    static WinixExplorerSettingsDialog *openSettings(WinixExplorerMainWindow &window)
    {
        window.actionCollection()->action(u"options_configure"_s)->trigger();
        auto dialog = window.findChild<WinixExplorerSettingsDialog *>();
        waitForNativePages(dialog);
        return dialog;
    }
    static void waitForNativePages(WinixExplorerSettingsDialog *dialog)
    {
        // kio-extras 25.04 creates the Trash controls asynchronously with a
        // contextless job callback. Wait for its form before dismissing it.
        if (dialog && dialog->trashSettings
            && !QTest::qWaitFor([dialog] {
                return dialog->trashSettings->widget()->findChild<QAbstractSpinBox *>();
            }, 10000)) {
            qFatal("The native Trash settings module did not finish loading");
        }
    }
    static void showWindow(WinixExplorerMainWindow &window)
    {
        window.openDirectories({QUrl::fromLocalFile(QDir::tempPath())}, false);
        window.resize(1100, 760);
        window.show();
    }
    static bool expectPlugin() { return qEnvironmentVariableIsSet("WINIX_SETTINGS_PREVIEW"); }
    static QString currentTabName(WinixExplorerSettingsDialog *dialog)
    {
        auto *tabs = dialog->findChild<QTabWidget *>(u"winixSettingsTabs"_s);
        // KDE can assign accelerators after a native dialog is shown.
        return tabs->tabText(tabs->currentIndex()).remove(QLatin1Char('&'));
    }

private Q_SLOTS:
    void initTestCase()
    {
        QCoreApplication::setApplicationName(u"winixexplorer"_s);
        QApplication::setApplicationDisplayName(u"Winix Explorer"_s);
        KLocalizedString::setApplicationDomain("winixexplorer");
    }
    void init()
    {
        if (!qEnvironmentVariableIsSet("WINIX_SETTINGS_RESTART")) {
            auto config = storage();
            config.clear();
            config.setValue(u"media/autoPlay"_s, false);
            config.sync();
        }
    }
    void optionalPageAndRouting_data()
    {
        QTest::addColumn<bool>("rtl");
        QTest::addColumn<bool>("dark");
        QTest::newRow("light-ltr") << false << false;
        QTest::newRow("light-rtl") << true << false;
        QTest::newRow("dark-ltr") << false << true;
        QTest::newRow("dark-rtl") << true << true;
    }
    void optionalPageAndRouting()
    {
        QFETCH(bool, rtl);
        QFETCH(bool, dark);
        const auto previous = QApplication::layoutDirection();
        const auto previousPalette = QApplication::palette();
        const auto restore = qScopeGuard([previous, previousPalette] {
            QApplication::setLayoutDirection(previous);
            QApplication::setPalette(previousPalette);
        });
        if (dark) {
            auto palette = previousPalette;
            palette.setColor(QPalette::Window, QColor("#202020"));
            palette.setColor(QPalette::WindowText, QColor("#eeeeee"));
            palette.setColor(QPalette::Base, QColor("#161616"));
            palette.setColor(QPalette::AlternateBase, QColor("#242424"));
            palette.setColor(QPalette::Text, QColor("#eeeeee"));
            palette.setColor(QPalette::Button, QColor("#383838"));
            palette.setColor(QPalette::ButtonText, QColor("#eeeeee"));
            palette.setColor(QPalette::Highlight, QColor("#2980b9"));
            palette.setColor(QPalette::HighlightedText, Qt::white);
            palette.setColor(QPalette::Disabled, QPalette::Text, QColor("#777777"));
            palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#777777"));
            QApplication::setPalette(palette);
        }
        QApplication::setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        WinixExplorerMainWindow window;
        showWindow(window);
        QPointer<WinixExplorerSettingsDialog> dialog = openSettings(window);
        QVERIFY(dialog && dialog->isVisible());
        auto pages = dialog->findChild<KPageWidget *>();
        QVERIFY(pages);
        const auto model = qobject_cast<KPageWidgetModel *>(pages->model());
        QVERIFY(model);
        QStringList names;
        for (int row = 0; row < model->rowCount(); ++row) {
            names << model->data(model->index(row, 0)).toString();
        }
        QCOMPARE(names.count(u"Winix"_s), 1);
        QVERIFY(!names.contains(u"Winix Preview"_s));
        auto *tabs = dialog->findChild<QTabWidget *>(u"winixSettingsTabs"_s);
        QVERIFY(tabs);
        QStringList tabNames;
        for (int i = 0; i < tabs->count(); ++i) {
            tabNames << tabs->tabText(i).remove(QLatin1Char('&'));
        }
        QCOMPARE(tabNames.contains(u"Winix Preview"_s), expectPlugin());
        if (!expectPlugin()) {
            QVERIFY(!window.findChild<QAction *>(u"previewSettings"_s));
            dialog->button(QDialogButtonBox::Ok)->click();
            QTRY_VERIFY(dialog.isNull());
            return;
        }
        QCOMPARE(tabNames.indexOf(u"Winix Preview"_s), 1);
        auto settings = window.findChild<QAction *>(u"previewSettings"_s);
        QVERIFY(settings && settings->isEnabled());
        settings->trigger();
        QCOMPARE(window.findChild<WinixExplorerSettingsDialog *>(), dialog.data());
        QCOMPARE(dialog->currentPage()->name(), u"Winix"_s);
        QCOMPARE(currentTabName(dialog), u"Winix Preview"_s);
        QVERIFY(!dialog->currentPage()->icon().pixmap(48).isNull());
        QVERIFY(!window.findChild<QDialog *>(u"previewSettingsDialog"_s));
        auto autoplay = dialog->findChild<QCheckBox *>(u"mediaAutoPlay"_s);
        QVERIFY(autoplay);
        autoplay->setChecked(true);
        auto firstPage = model->item(model->index(0, 0));
        QVERIFY(firstPage);
        dialog->setCurrentPage(firstPage);
        settings->trigger();
        QCOMPARE(dialog->currentPage()->name(), u"Winix"_s);
        QCOMPARE(currentTabName(dialog), u"Winix Preview"_s);
        QVERIFY(autoplay->isChecked());
        const auto shots = qEnvironmentVariable("WINIX_SETTINGS_SHOTS");
        if (!shots.isEmpty()) {
            QVERIFY(QDir().mkpath(shots));
            dialog->resize(900, 660);
            QTest::qWait(100);
            const auto name = (dark ? u"/dark"_s : u"/light"_s) + (rtl ? u"-rtl.png"_s : u"-ltr.png"_s);
            QVERIFY(dialog->grab().save(shots + name));
        }
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
        settings->trigger();
        dialog = window.findChild<WinixExplorerSettingsDialog *>();
        waitForNativePages(dialog);
        QVERIFY(dialog && dialog->currentPage()->name() == u"Winix");
        QCOMPARE(currentTabName(dialog), u"Winix Preview"_s);
        QVERIFY(!dialog->findChild<QCheckBox *>(u"mediaAutoPlay"_s)->isChecked());
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
    }
    void draftApplyCancelDefaultsAndRestart()
    {
        if (!expectPlugin()) { QSKIP("Winix Preview is intentionally absent."); }
        WinixExplorerMainWindow window;
        showWindow(window);
        QPointer<WinixExplorerSettingsDialog> dialog = openSettings(window);
        QVERIFY(dialog);
        dialog->showWinixPreviewSettings();
        auto autoplay = dialog->findChild<QCheckBox *>(u"mediaAutoPlay"_s);
        auto limit = dialog->findChild<QSlider *>(u"previewSizeLimit"_s);
        QVERIFY(autoplay && limit);
        QVERIFY(!dialog->button(QDialogButtonBox::Apply)->isEnabled());
        autoplay->setChecked(true);
        limit->setValue(0);
        QVERIFY(dialog->button(QDialogButtonBox::Apply)->isEnabled());
        QVERIFY(!storage().value(u"media/autoPlay"_s, false).toBool());
        dialog->button(QDialogButtonBox::Apply)->click();
        QVERIFY(dialog && dialog->isVisible());
        QVERIFY(storage().value(u"media/autoPlay"_s).toBool());
        QCOMPARE(storage().value(u"preview/sizeLimitBytes"_s).toLongLong(), 64LL * 1024 * 1024);
        QVERIFY(!dialog->button(QDialogButtonBox::Apply)->isEnabled());
        autoplay->setChecked(false);
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(storage().value(u"media/autoPlay"_s).toBool());

        QProcess restarted;
        auto environment = QProcessEnvironment::systemEnvironment();
        environment.insert(u"WINIX_SETTINGS_RESTART"_s, u"1"_s);
        restarted.setProcessEnvironment(environment);
        restarted.start(QCoreApplication::applicationFilePath(), {u"savedPreferences"_s});
        QVERIFY(restarted.waitForFinished(20000));
        QCOMPARE(restarted.exitStatus(), QProcess::NormalExit);
        QVERIFY2(restarted.exitCode() == 0, restarted.readAllStandardOutput().constData());

        dialog = openSettings(window);
        dialog->button(QDialogButtonBox::RestoreDefaults)->click();
        QVERIFY(storage().value(u"media/autoPlay"_s).toBool());
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(storage().value(u"media/autoPlay"_s).toBool());
        dialog = openSettings(window);
        dialog->button(QDialogButtonBox::RestoreDefaults)->click();
        dialog->button(QDialogButtonBox::Ok)->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(!storage().value(u"media/autoPlay"_s).toBool());
        QCOMPARE(storage().value(u"preview/sizeLimitBytes"_s).toLongLong(), 1024LL * 1024 * 1024);
    }
    void savedPreferences()
    {
        if (!qEnvironmentVariableIsSet("WINIX_SETTINGS_RESTART")) { QSKIP("Fresh-process persistence check."); }
        WinixExplorerMainWindow window;
        showWindow(window);
        QPointer<WinixExplorerSettingsDialog> dialog = openSettings(window);
        QVERIFY(dialog);
        QVERIFY(dialog->findChild<QCheckBox *>(u"mediaAutoPlay"_s)->isChecked());
        QCOMPARE(dialog->findChild<QSlider *>(u"previewSizeLimit"_s)->value(), 0);
        dialog->button(QDialogButtonBox::Cancel)->click();
    }
    void saveFailureKeepsSettingsOpen()
    {
        if (!expectPlugin()) { QSKIP("Winix Preview is intentionally absent."); }
        WinixExplorerMainWindow window;
        showWindow(window);
        QPointer<WinixExplorerSettingsDialog> dialog = openSettings(window);
        QVERIFY(dialog);
        auto autoplay = dialog->findChild<QCheckBox *>(u"mediaAutoPlay"_s);
        QVERIFY(autoplay);
        autoplay->setChecked(true);
        const auto file = storage().fileName();
        const auto directory = QFileInfo(file).absolutePath();
        const auto filePermissions = QFile::permissions(file);
        const auto directoryPermissions = QFile::permissions(directory);
        const auto restore = qScopeGuard([&] {
            QFile::setPermissions(directory, directoryPermissions);
            QFile::setPermissions(file, filePermissions);
        });
        QVERIFY(QFile::setPermissions(file, QFileDevice::ReadOwner));
        QVERIFY(QFile::setPermissions(directory, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        dialog->button(QDialogButtonBox::Ok)->click();
        QVERIFY(dialog && dialog->isVisible());
        QCOMPARE(dialog->currentPage()->name(), u"Winix"_s);
        QCOMPARE(currentTabName(dialog), u"Winix Preview"_s);
        auto error = dialog->findChild<QLabel *>(u"settingsError"_s);
        QVERIFY(error && error->isVisible());
        QVERIFY(dialog->button(QDialogButtonBox::Apply)->isEnabled());
        QVERIFY(QFile::setPermissions(directory, directoryPermissions));
        QVERIFY(QFile::setPermissions(file, filePermissions));
        dialog->button(QDialogButtonBox::Ok)->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(storage().value(u"media/autoPlay"_s).toBool());
    }
};

QTEST_MAIN(SettingsIntegrationTest)
#include "settingsintegrationtest.moc"
