// SPDX-License-Identifier: GPL-2.0-or-later
#include "settingspage.h"
#include <QCheckBox>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QTemporaryDir>
#include <QtTest>

class SettingsTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_profile;
    QString target() const { return m_profile.filePath(QStringLiteral("config/xdg-desktop-portal/kde-portals.conf")); }
private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_profile.isValid());
        for (const auto *category : {"CONFIG", "DATA", "STATE"}) {
            const auto path = m_profile.filePath(QString::fromLatin1(category).toLower());
            QDir().mkpath(path);
            const QByteArray variable = QByteArray("XDG_") + category + "_HOME";
            qputenv(variable.constData(), QFile::encodeName(path));
        }
        const auto system = m_profile.filePath(QStringLiteral("system"));
        QDir().mkpath(system + QStringLiteral("/xdg-desktop-portal"));
        QFile config(system + QStringLiteral("/xdg-desktop-portal/kde-portals.conf")); QVERIFY(config.open(QIODevice::WriteOnly)); config.write("[preferred]\ndefault=kde\n"); config.close();
        qputenv("XDG_CONFIG_DIRS", QFile::encodeName(system));
    }
    void noApplyDoesNotEnable()
    {
        FileChooserSettingsPage page;
        auto *enabled = page.findChild<QCheckBox *>(QStringLiteral("enableWinixFileChooser"));
        auto *extra = page.findChild<QCheckBox *>(QStringLiteral("routeWinixFileChooserToolkits"));
        QVERIFY(enabled); QVERIFY(extra); QVERIFY(!enabled->isChecked()); QVERIFY(!extra->isChecked()); QVERIFY(!extra->isEnabled());
        enabled->setChecked(true); QVERIFY(extra->isEnabled());
        QVERIFY(page.findChild<QLabel *>(QStringLiteral("WinixFileChooserSavedNotice"))->isHidden());
        QVERIFY(!QFile::exists(target()));
    }
    void applyAndRestore()
    {
        FileChooserSettingsPage page;
        auto *enabled = page.findChild<QCheckBox *>(QStringLiteral("enableWinixFileChooser"));
        enabled->setChecked(true); QVERIFY(page.applySettings());
        auto *notice = page.findChild<QLabel *>(QStringLiteral("WinixFileChooserSavedNotice"));
        QVERIFY(notice); QVERIFY(!notice->isHidden());
        QCOMPARE(notice->text(), QStringLiteral("Settings saved."));
        QFile config(target()); QVERIFY(config.open(QIODevice::ReadOnly)); QVERIFY(config.readAll().contains("FileChooser=winix")); config.close();
        page.restoreDefaults(); QVERIFY(!enabled->isChecked());
        QVERIFY(notice->isHidden());
        QVERIFY(QFile::exists(target())); // Defaults remain unapplied until Apply.
        QVERIFY(page.applySettings()); QVERIFY(!QFile::exists(target()));
        QVERIFY(!notice->isHidden());
    }
};
QTEST_MAIN(SettingsTest)
#include "settingspagetest.moc"
