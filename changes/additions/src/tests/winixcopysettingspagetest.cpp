// SPDX-License-Identifier: GPL-2.0-or-later
#include "settings/winixexplorersettingsdialog.h"
#include "settings/winixcopy/winixcopysettingspage.h"

#include <KLocalizedString>
#include <KPageWidget>
#include <KPageWidgetModel>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTabWidget>

using namespace Qt::StringLiterals;

class WinixCopySettingsPageTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_fixture;
    QString desktopConfig() const { return m_fixture.path() + u"/desktop config"_s; }
    QString program() const { return m_fixture.path() + u"/prefix/bin/winix-copy"_s; }
    QSettings storage() const { return QSettings(desktopConfig() + u"/winixcopyrc"_s, QSettings::IniFormat); }
    static QCheckBox *option(QWidget &page) { return page.findChild<QCheckBox *>(u"enableWinixCopy"_s); }
    static QByteArray read(const QString &path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }
    void install(const QByteArray &body = {})
    {
        QVERIFY(QDir().mkpath(QFileInfo(program()).absolutePath()));
        QFile file(program());
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        const QByteArray script = body.isEmpty() ? QByteArray(
            "printf '%s\\n' \"$@\" > \"$XDG_CONFIG_HOME/arguments\"\n"
            "printf '%s\\n' \"$XDG_DATA_HOME\" \"$XDG_CACHE_HOME\" > \"$XDG_CONFIG_HOME/environment\"\n"
            "case $1 in --enable) value=true;; --disable) value=false;; *) exit 2;; esac\n"
            "printf '[Integration]\\nEnabled=%s\\n' \"$value\" > \"$XDG_CONFIG_HOME/winixcopyrc\"\n") : body;
        QVERIFY(file.write("#!/bin/sh\n" + script) > 0);
        file.close();
        QVERIFY(file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
    }
    void save(bool value)
    {
        auto settings = storage();
        settings.setValue(u"Integration/Enabled"_s, value);
        settings.sync();
        QCOMPARE(settings.status(), QSettings::NoError);
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_fixture.isValid());
        QStandardPaths::setTestModeEnabled(!qEnvironmentVariableIsSet("WINIXCOPY_SETTINGS_TEST_PROFILE"));
        QCoreApplication::setApplicationName(u"winixexplorer"_s);
        KLocalizedString::setApplicationDomain("winixexplorer");
        qputenv("WINIXCOPY_PREFIX", (m_fixture.path() + u"/prefix"_s).toUtf8());
        qputenv("WINIXEXPLORER_DESKTOP_CONFIG_HOME", desktopConfig().toUtf8());
        qputenv("WINIXEXPLORER_DESKTOP_DATA_HOME", (m_fixture.path() + u"/desktop data"_s).toUtf8());
        qputenv("WINIXEXPLORER_DESKTOP_CACHE_HOME", (m_fixture.path() + u"/desktop cache"_s).toUtf8());
    }
    void init()
    {
        QDir(desktopConfig()).removeRecursively();
        QVERIFY(QDir().mkpath(desktopConfig()));
        QFile::remove(program());
    }
    void missingProgram()
    {
        WinixCopySettingsPage page;
        QVERIFY(option(page));
        QVERIFY(!option(page)->isChecked());
        QVERIFY(!option(page)->isEnabled());
        page.restoreDefaults();
        QVERIFY(!option(page)->isChecked());
        QVERIFY(page.applySettings());
        QVERIFY(!QFileInfo::exists(desktopConfig() + u"/winixcopyrc"_s));
    }
    void installedDefaultAndCancellation()
    {
        install();
        {
            WinixCopySettingsPage page;
            QVERIFY(option(page)->isChecked());
            QVERIFY(option(page)->isEnabled());
            option(page)->setChecked(false);
        }
        QVERIFY(!QFileInfo::exists(desktopConfig() + u"/winixcopyrc"_s));
        WinixCopySettingsPage reopened;
        QVERIFY(option(reopened)->isChecked());
        QVERIFY(reopened.applySettings());
        QCOMPARE(read(desktopConfig() + u"/arguments"_s), QByteArray("--enable\n--background\n"));
        QVERIFY(storage().value(u"Integration/Enabled"_s).toBool());
    }
    void savedChoiceDefaultsAndDesktopEnvironment()
    {
        install();
        save(false);
        {
            WinixCopySettingsPage page;
            QVERIFY(!option(page)->isChecked());
            QVERIFY(page.applySettings());
            QVERIFY(read(desktopConfig() + u"/arguments"_s).isEmpty());
            page.restoreDefaults();
            QVERIFY(option(page)->isChecked());
        }
        QVERIFY(!storage().value(u"Integration/Enabled"_s).toBool());
        WinixCopySettingsPage page;
        option(page)->setChecked(true);
        QVERIFY(page.applySettings());
        QCOMPARE(read(desktopConfig() + u"/environment"_s),
                 (m_fixture.path() + u"/desktop data\n"_s + m_fixture.path() + u"/desktop cache\n"_s).toUtf8());
        WinixCopySettingsPage reopened;
        QVERIFY(option(reopened)->isChecked());
        option(reopened)->setChecked(false);
        QVERIFY(reopened.applySettings());
        QCOMPARE(read(desktopConfig() + u"/arguments"_s), QByteArray("--disable\n--background\n"));
        QVERIFY(!storage().value(u"Integration/Enabled"_s).toBool());
        // An untouched page must not overwrite a change made by WinixCopy itself.
        save(true);
        QVERIFY(reopened.applySettings());
        QVERIFY(storage().value(u"Integration/Enabled"_s).toBool());
        WinixCopySettingsPage clean;
        QVERIFY(option(clean)->isChecked());
        save(false);
        clean.restoreDefaults();
        QVERIFY(clean.applySettings());
        QVERIFY(storage().value(u"Integration/Enabled"_s).toBool());
    }
    void failedCommandRetainsDraft()
    {
        install("printf 'fixture failure\\n' >&2\nexit 1\n");
        save(false);
        WinixCopySettingsPage page;
        option(page)->setChecked(true);
        QVERIFY(!page.applySettings());
        auto *error = page.findChild<QLabel *>(u"WinixCopySettingsError"_s);
        QVERIFY(error && !error->isHidden());
        QVERIFY(error->text().contains(u"fixture failure"_s));
        QVERIFY(option(page)->isChecked());
        QVERIFY(!storage().value(u"Integration/Enabled"_s).toBool());
        install();
        QVERIFY(page.applySettings());
        QVERIFY(error->isHidden());
        QVERIFY(storage().value(u"Integration/Enabled"_s).toBool());
    }
    void removedProgram()
    {
        install();
        save(false);
        WinixCopySettingsPage page;
        option(page)->setChecked(true);
        QVERIFY(QFile::remove(program()));
        QVERIFY(!page.applySettings());
        QVERIFY(!storage().value(u"Integration/Enabled"_s).toBool());
    }
    void logDefaultsDraftAndCancel()
    {
        install(); save(false);
        {
            WinixCopySettingsPage page;
            auto *enabled = page.findChild<QCheckBox *>(u"enableWinixCopyLogs"_s);
            auto *automatic = page.findChild<QCheckBox *>(u"autoDeleteWinixCopyLogs"_s);
            auto *days = page.findChild<QSpinBox *>(u"WinixCopyLogRetentionValue"_s);
            auto *unit = page.findChild<QComboBox *>(u"WinixCopyLogRetentionUnit"_s);
            auto *folder = page.findChild<QLineEdit *>(u"WinixCopyLogDirectory"_s);
            QVERIFY(enabled && automatic && days && unit && folder);
            QVERIFY(days->suffix().isEmpty()); QCOMPARE(unit->count(), 3); QCOMPARE(unit->currentData().toString(), u"days"_s);
            QVERIFY(enabled->isChecked()); QVERIFY(automatic->isChecked()); QCOMPARE(days->value(), 14); QVERIFY(QDir::isAbsolutePath(folder->text()));
            unit->setCurrentIndex(2);
            automatic->setChecked(false); QVERIFY(!days->isEnabled()); QVERIFY(!unit->isEnabled());
            enabled->setChecked(false); folder->setText(m_fixture.path() + u"/draft"_s); days->setValue(90);
        }
        QVERIFY(!storage().contains(u"Logs/Enabled"_s));
        auto ini = storage(); ini.setValue(u"Logs/Enabled"_s, false); ini.setValue(u"Logs/AutoDelete"_s, false); ini.setValue(u"Logs/RetentionDays"_s, 30); ini.sync();
        WinixCopySettingsPage page;
        QVERIFY(!page.findChild<QCheckBox *>(u"enableWinixCopyLogs"_s)->isChecked());
        QCOMPARE(page.findChild<QSpinBox *>(u"WinixCopyLogRetentionValue"_s)->value(), 30);
        page.restoreDefaults();
        QVERIFY(page.findChild<QCheckBox *>(u"enableWinixCopyLogs"_s)->isChecked());
        QVERIFY(page.findChild<QCheckBox *>(u"autoDeleteWinixCopyLogs"_s)->isChecked());
        QCOMPARE(page.findChild<QSpinBox *>(u"WinixCopyLogRetentionValue"_s)->value(), 14);
        QCOMPARE(page.findChild<QComboBox *>(u"WinixCopyLogRetentionUnit"_s)->currentData().toString(), u"days"_s);
        QVERIFY(!storage().value(u"Logs/Enabled"_s).toBool());
    }
    void realLogBackend()
    {
        if (qEnvironmentVariableIsEmpty("WINIXCOPY_SETTINGS_TEST_PROGRAM")) QSKIP("Set WINIXCOPY_SETTINGS_TEST_PROGRAM to exercise the real Winix Copy settings CLI.");
        install("exec \"$WINIXCOPY_SETTINGS_TEST_PROGRAM\" \"$@\"\n"); save(false);
        WinixCopySettingsPage page;
        page.findChild<QCheckBox *>(u"enableWinixCopyLogs"_s)->setChecked(false);
        page.findChild<QCheckBox *>(u"autoDeleteWinixCopyLogs"_s)->setChecked(false);
        const auto folder = m_fixture.path() + u"/real logs العربية"_s;
        page.findChild<QLineEdit *>(u"WinixCopyLogDirectory"_s)->setText(folder);
        page.findChild<QSpinBox *>(u"WinixCopyLogRetentionValue"_s)->setValue(30);
        QVERIFY(page.applySettings());
        auto ini = storage(); QVERIFY(!ini.value(u"Logs/Enabled"_s).toBool()); QVERIFY(!ini.value(u"Logs/AutoDelete"_s).toBool());
        QCOMPARE(ini.value(u"Logs/Directory"_s).toString(), folder); QCOMPARE(ini.value(u"Logs/RetentionDays"_s).toInt(), 30);
        QVERIFY(!ini.value(u"Integration/Enabled"_s).toBool());
        WinixCopySettingsPage reopened;
        QCOMPARE(reopened.findChild<QLineEdit *>(u"WinixCopyLogDirectory"_s)->text(), folder);
        QFile file(m_fixture.path()+u"/not a folder"_s); QVERIFY(file.open(QIODevice::WriteOnly)); file.close();
        reopened.findChild<QLineEdit *>(u"WinixCopyLogDirectory"_s)->setText(file.fileName());
        QVERIFY(!reopened.applySettings());
        QCOMPARE(storage().value(u"Logs/Directory"_s).toString(), folder);
        QVERIFY(!reopened.findChild<QLabel *>(u"WinixCopySettingsError"_s)->isHidden());
    }
    void automaticCloseDefaultsCancelAndSave()
    {
        if (qEnvironmentVariableIsEmpty("WINIXCOPY_SETTINGS_TEST_PROGRAM")) QSKIP("Real Winix Copy backend required.");
        install("exec \"$WINIXCOPY_SETTINGS_TEST_PROGRAM\" \"$@\"\n"); save(false);
        {
            WinixCopySettingsPage page;
            auto *automatic = page.findChild<QCheckBox *>(u"autoCloseWinixCopy"_s);
            QVERIFY(automatic && automatic->isEnabled() && automatic->isChecked());
            automatic->setChecked(false);
        }
        QVERIFY(!storage().contains(u"Window/AutoClose"_s));
        WinixCopySettingsPage page;
        auto *automatic = page.findChild<QCheckBox *>(u"autoCloseWinixCopy"_s);
        automatic->setChecked(false); QVERIFY(page.applySettings());
        QVERIFY(!storage().value(u"Window/AutoClose"_s, true).toBool());
        QVERIFY(!storage().value(u"Integration/Enabled"_s).toBool());
        QVERIFY(!storage().contains(u"Logs/Enabled"_s));
        WinixCopySettingsPage reopened;
        QVERIFY(!reopened.findChild<QCheckBox *>(u"autoCloseWinixCopy"_s)->isChecked());
        reopened.restoreDefaults(); QVERIFY(reopened.findChild<QCheckBox *>(u"autoCloseWinixCopy"_s)->isChecked());
        // Keep integration off while applying the restored window/log defaults.
        option(reopened)->setChecked(false); QVERIFY(reopened.applySettings());
        QVERIFY(storage().value(u"Window/AutoClose"_s).toBool());
        QVERIFY(!storage().value(u"Integration/Enabled"_s).toBool());
    }
    void titleBarDefaultsCancelAndSave()
    {
        if (qEnvironmentVariableIsEmpty("WINIXCOPY_SETTINGS_TEST_PROGRAM")) QSKIP("Real Winix Copy backend required.");
        install("exec \"$WINIXCOPY_SETTINGS_TEST_PROGRAM\" \"$@\"\n"); save(false);
        {
            WinixCopySettingsPage page;
            auto *title = page.findChild<QCheckBox *>(u"windowsStyleTitleBarWinixCopy"_s);
            QVERIFY(title && title->isEnabled() && title->isChecked());
            title->setChecked(false);
        }
        QVERIFY(!storage().contains(u"Window/WindowsStyleTitleBar"_s));
        WinixCopySettingsPage page;
        page.findChild<QCheckBox *>(u"windowsStyleTitleBarWinixCopy"_s)->setChecked(false);
        QVERIFY(page.applySettings());
        QVERIFY(!storage().value(u"Window/WindowsStyleTitleBar"_s,true).toBool());
        QVERIFY(storage().value(u"Window/AutoClose"_s,true).toBool());
        QVERIFY(!storage().value(u"Integration/Enabled"_s).toBool());
        WinixCopySettingsPage reopened;
        QVERIFY(!reopened.findChild<QCheckBox *>(u"windowsStyleTitleBarWinixCopy"_s)->isChecked());
        reopened.findChild<QCheckBox *>(u"autoCloseWinixCopy"_s)->setChecked(false);
        QVERIFY(reopened.applySettings());
        QVERIFY(!storage().value(u"Window/WindowsStyleTitleBar"_s,true).toBool());
        reopened.restoreDefaults();
        QVERIFY(reopened.findChild<QCheckBox *>(u"windowsStyleTitleBarWinixCopy"_s)->isChecked());
        QVERIFY(!storage().value(u"Window/WindowsStyleTitleBar"_s,true).toBool());
        option(reopened)->setChecked(false);
        QVERIFY(reopened.applySettings());
        QVERIFY(storage().value(u"Window/WindowsStyleTitleBar"_s,false).toBool());
    }
    void invalidStoredRetentionUsesDefaults()
    {
        install(); save(false);
        auto ini = storage(); ini.setValue(u"Logs/RetentionUnit"_s, u"minutes"_s);
        for (const auto &bad : QList<QVariant>{0, -1, 36501, true, 1.5, u""_s, u"abc"_s, u"1.5"_s, u"999999999999999999999999"_s}) {
            ini.setValue(u"Logs/RetentionValue"_s, bad); ini.sync();
            WinixCopySettingsPage page;
            QCOMPARE(page.findChild<QSpinBox *>(u"WinixCopyLogRetentionValue"_s)->value(), 14);
            QCOMPARE(page.findChild<QComboBox *>(u"WinixCopyLogRetentionUnit"_s)->currentData().toString(), u"days"_s);
        }
        ini.setValue(u"Logs/RetentionValue"_s, 2);
        for (const auto &bad : {u""_s, u"seconds"_s, u"Days"_s}) {
            ini.setValue(u"Logs/RetentionUnit"_s, bad); ini.sync();
            WinixCopySettingsPage page;
            QCOMPARE(page.findChild<QSpinBox *>(u"WinixCopyLogRetentionValue"_s)->value(), 14);
            QCOMPARE(page.findChild<QComboBox *>(u"WinixCopyLogRetentionUnit"_s)->currentData().toString(), u"days"_s);
        }
        ini.remove(u"Logs/RetentionValue"_s); ini.setValue(u"Logs/RetentionUnit"_s, u"minutes"_s); ini.sync();
        WinixCopySettingsPage page;
        QCOMPARE(page.findChild<QSpinBox *>(u"WinixCopyLogRetentionValue"_s)->value(), 14);
        QCOMPARE(page.findChild<QComboBox *>(u"WinixCopyLogRetentionUnit"_s)->currentData().toString(), u"days"_s);
    }
    void realRetentionUnits_data()
    {
        QTest::addColumn<QString>("unit"); QTest::addColumn<int>("amount");
        for (const auto &unit : {u"days"_s, u"hours"_s, u"minutes"_s})
            for (int amount : {1, 90, 36500})
                QTest::newRow(qPrintable(unit+QString::number(amount))) << unit << amount;
    }
    void realRetentionUnits()
    {
        if (qEnvironmentVariableIsEmpty("WINIXCOPY_SETTINGS_TEST_PROGRAM")) QSKIP("Real Winix Copy backend required.");
        QFETCH(QString, unit); QFETCH(int, amount);
        install("exec \"$WINIXCOPY_SETTINGS_TEST_PROGRAM\" \"$@\"\n"); save(false);
        WinixCopySettingsPage page;
        auto *number = page.findChild<QSpinBox *>(u"WinixCopyLogRetentionValue"_s);
        auto *units = page.findChild<QComboBox *>(u"WinixCopyLogRetentionUnit"_s);
        number->setValue(amount); units->setCurrentIndex(units->findData(unit));
        QVERIFY(page.applySettings());
        QCOMPARE(storage().value(u"Logs/RetentionValue"_s).toInt(), amount);
        QCOMPARE(storage().value(u"Logs/RetentionUnit"_s).toString(), unit);
        WinixCopySettingsPage reopened;
        QCOMPARE(reopened.findChild<QSpinBox *>(u"WinixCopyLogRetentionValue"_s)->value(), amount);
        QCOMPARE(reopened.findChild<QComboBox *>(u"WinixCopyLogRetentionUnit"_s)->currentData().toString(), unit);
        auto *automatic = reopened.findChild<QCheckBox *>(u"autoDeleteWinixCopyLogs"_s);
        automatic->setChecked(false); QVERIFY(reopened.applySettings());
        automatic->setChecked(true); QVERIFY(reopened.applySettings());
        QCOMPARE(storage().value(u"Logs/RetentionUnit"_s).toString(), unit);
        reopened.restoreDefaults();
        option(reopened)->setChecked(false); // Keep this isolated log test's integration disabled.
        QVERIFY(reopened.applySettings());
        QCOMPARE(storage().value(u"Logs/RetentionValue"_s).toInt(), 14);
        QCOMPARE(storage().value(u"Logs/RetentionUnit"_s).toString(), u"days"_s);
    }
    void numericEntryValidation_data()
    {
        QTest::addColumn<QString>("input");
        for (const auto &input : {u""_s, u"0"_s, u"-1"_s, u"abc"_s, u"1.5"_s, u"99999999999999999999"_s, u"1"_s, u"36500"_s})
            QTest::newRow(qPrintable(input.isEmpty() ? u"empty"_s : input)) << input;
    }
    void numericEntryValidation()
    {
        if (qEnvironmentVariableIsEmpty("WINIXCOPY_SETTINGS_TEST_PROGRAM")) QSKIP("Real Winix Copy backend required.");
        QFETCH(QString, input);
        install("exec \"$WINIXCOPY_SETTINGS_TEST_PROGRAM\" \"$@\"\n"); save(false);
        WinixCopySettingsPage page; page.show();
        auto *number = page.findChild<QSpinBox *>(u"WinixCopyLogRetentionValue"_s);
        auto *units = page.findChild<QComboBox *>(u"WinixCopyLogRetentionUnit"_s);
        units->setCurrentIndex(2);
        number->setFocus(); QTest::keyClick(number, Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(number, Qt::Key_Backspace); QTest::keyClicks(number, input);
        units->setFocus(); number->interpretText();
        QVERIFY(number->value() >= 1 && number->value() <= 36500);
        if (input == u"1"_s || input == u"36500"_s) QCOMPARE(number->value(), input.toInt());
        QVERIFY(page.applySettings());
        QCOMPARE(storage().value(u"Logs/RetentionValue"_s).toInt(), number->value());
        QCOMPARE(storage().value(u"Logs/RetentionUnit"_s).toString(), u"minutes"_s);
    }
    void dialogPageAndFailedAccept_data()
    {
        QTest::addColumn<bool>("rtl");
        QTest::addColumn<bool>("dark");
        QTest::newRow("light-ltr") << false << false;
        QTest::newRow("light-rtl") << true << false;
        QTest::newRow("dark-ltr") << false << true;
        QTest::newRow("dark-rtl") << true << true;
    }
    void dialogPageAndFailedAccept()
    {
        QFETCH(bool, rtl);
        QFETCH(bool, dark);
        const auto originalPalette = QApplication::palette();
        if (dark) {
            auto palette = originalPalette;
            palette.setColor(QPalette::Window, QColor(49, 54, 59));
            palette.setColor(QPalette::Base, QColor(35, 38, 41));
            palette.setColor(QPalette::Button, QColor(49, 54, 59));
            for (auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText}) palette.setColor(role, Qt::white);
            QApplication::setPalette(palette);
        }
        QApplication::setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        install("printf 'fixture failure\\n' >&2\nexit 1\n");
        save(false);
        WinixExplorerSettingsDialog dialog(QUrl::fromLocalFile(QDir::tempPath()));
        dialog.show();
        if (dialog.trashSettings) {
            QTRY_VERIFY_WITH_TIMEOUT(dialog.trashSettings->widget()->findChild<QAbstractSpinBox *>(), 10000);
        }
        auto *pages = dialog.findChild<KPageWidget *>();
        QVERIFY(pages);
        auto *model = qobject_cast<KPageWidgetModel *>(pages->model());
        QVERIFY(model);
        QStringList names;
        for (int row = 0; row < model->rowCount(); ++row) {
            names << model->data(model->index(row, 0)).toString();
        }
        QCOMPARE(names.count(u"Winix"_s), 1);
        QCOMPARE(names.last(), u"Winix"_s);
        for (const auto &name : {u"This PC"_s, u"Winix Preview"_s, u"Experience"_s, u"Winix Copy"_s}) {
            QVERIFY(!names.contains(name));
        }
        auto *item = model->item(model->index(names.indexOf(u"Winix"_s), 0));
        auto *tabs = item->widget()->findChild<QTabWidget *>(u"winixSettingsTabs"_s);
        QVERIFY(tabs);
        names.clear();
        for (int i = 0; i < tabs->count(); ++i) {
            names << tabs->tabText(i);
        }
        QCOMPARE(names.first(), u"General"_s);
        const int thisPcIndex = names.indexOf(u"This PC"_s);
        QVERIFY(thisPcIndex >= 1);
        QVERIFY(tabs->tabIcon(thisPcIndex).isNull());
        const int previewIndex = names.indexOf(u"Winix Preview"_s);
        const int experienceIndex = names.indexOf(u"Experience"_s);
        const int copyIndex = names.indexOf(u"Winix Copy"_s);
        QVERIFY(copyIndex >= 0);
        QCOMPARE(thisPcIndex, previewIndex >= 0 ? previewIndex + 1 : 1);
        if (previewIndex >= 0) {
            QCOMPARE(previewIndex, 1);
        }
        if (experienceIndex >= 0) {
            QCOMPARE(copyIndex, experienceIndex + 1);
            QCOMPARE(experienceIndex, thisPcIndex + 1);
        } else {
            QCOMPARE(copyIndex, thisPcIndex + 1);
        }
        QCOMPARE(copyIndex, tabs->count() - 1);
        QVERIFY(!item->icon().pixmap(32).isNull());
        dialog.setCurrentPage(item);
        tabs->setCurrentIndex(copyIndex);
        option(dialog)->setChecked(true);
        // A failed Apply must reveal the affected tab even from another page.
        tabs->setCurrentIndex(0);
        dialog.setCurrentPage(model->item(model->index(0, 0)));
        dialog.accept();
        QVERIFY(dialog.isVisible());
        QCOMPARE(dialog.currentPage(), item);
        QCOMPARE(tabs->currentIndex(), copyIndex);
        QVERIFY(option(dialog)->isVisible());
        QVERIFY(!storage().value(u"Integration/Enabled"_s).toBool());
        install();
        dialog.button(QDialogButtonBox::Apply)->click();
        QVERIFY(dialog.isVisible());
        QVERIFY(storage().value(u"Integration/Enabled"_s).toBool());
        const QString shots = qEnvironmentVariable("WINIXCOPY_SETTINGS_SHOTS");
        if (!shots.isEmpty()) {
            QVERIFY(QDir().mkpath(shots));
            dialog.resize(850, 650);
            QTest::qWait(50);
            QVERIFY(dialog.grab().save(shots + (dark ? u"/dark"_s : u"/light"_s) + (rtl ? u"-rtl.png"_s : u"-ltr.png"_s)));
        }
        dialog.reject();
        QApplication::setPalette(originalPalette);
        QVERIFY(storage().value(u"Integration/Enabled"_s).toBool());
    }
};

QTEST_MAIN(WinixCopySettingsPageTest)
#include "winixcopysettingspagetest.moc"
