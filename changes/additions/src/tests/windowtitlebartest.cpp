// SPDX-License-Identifier: GPL-2.0-or-later
#include "winixexplorermainwindow.h"
#include "settings/winixexplorersettingsdialog.h"
#include "plugins/explorerexperiencehost.h"
#include "plugins/experiencesettingsplugin.h"
#include <KConfigGroup>
#include <KLocalizedString>
#include <KSharedConfig>
#include <QAbstractButton>
#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QMenuBar>
#include <QTemporaryDir>
#include <QTest>

class WindowTitleBarTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_files;
private Q_SLOTS:
    void initTestCase()
    {
        QCoreApplication::setApplicationName(QStringLiteral("winixexplorer"));
        KLocalizedString::setApplicationDomain("winixexplorer");
        KConfigGroup group(KSharedConfig::openConfig(QStringLiteral("winixexplorerrc")), QStringLiteral("ExplorerExperience"));
        group.deleteEntry("WindowsStyleTitleBar");
        QVERIFY(group.sync());
    }
    void decorationLifecycle()
    {
        WinixExplorerMainWindow first;
        first.openDirectories({QUrl::fromLocalFile(m_files.path())}, false);
        first.setWindowIcon(QIcon::fromTheme(QStringLiteral("org.winix.Explorer")));
        first.resize(1000,680);
        first.show();
        QVERIFY(QTest::qWaitForWindowExposed(&first));
        WinixExplorerMainWindow second;
        second.openDirectories({QUrl::fromLocalFile(m_files.path())}, false);
        auto *caption = first.findChild<QWidget *>(QStringLiteral("windowsTitleBar"));
        const auto *settings = WinixExplorer::ExplorerExperience::settingsPlugin();
        if (!qEnvironmentVariableIsSet("WINIX_TITLEBAR_PROVIDER")) {
            QVERIFY(!caption);
            QVERIFY(!first.windowFlags().testFlag(Qt::FramelessWindowHint));
            return;
        }
        QVERIFY(settings);
        QVERIFY(caption);
        QVERIFY(caption->isVisible());
        QVERIFY(first.windowFlags().testFlag(Qt::FramelessWindowHint));
        QCOMPARE(caption->height(),30);
        QVERIFY(first.centralWidget()->geometry().top() >= caption->geometry().bottom());
        const auto *menu = first.menuBar();
        const auto initialSize = first.size();
        auto *maximize = caption->findChild<QAbstractButton *>(QStringLiteral("titleBarMaximize"));
        auto *minimize = caption->findChild<QAbstractButton *>(QStringLiteral("titleBarMinimize"));
        auto *close = caption->findChild<QAbstractButton *>(QStringLiteral("titleBarClose"));
        QVERIFY(maximize && minimize && close);
        for (auto *button : {maximize,minimize,close}) QCOMPARE(button->size(),QSize(46,30));
        qInfo()<<"Title bar flags/constraints"<<first.windowFlags()<<first.minimumSize()<<first.maximumSize();
        QVERIFY(maximize->isEnabled());
        QTest::mouseClick(maximize,Qt::LeftButton);
        QTRY_VERIFY(first.isMaximized());
        QTest::mouseClick(maximize,Qt::LeftButton);
        QTRY_VERIFY(!first.isMaximized());
        QTRY_COMPARE(first.size(),initialSize);
        QTest::mouseDClick(caption,Qt::LeftButton,Qt::NoModifier,QPoint(300,15));
        QTRY_VERIFY(first.isMaximized());
        first.showNormal();
        QTRY_VERIFY(!first.isMaximized());
        first.showFullScreen();
        QTRY_VERIFY(caption->isHidden());
        QCOMPARE(first.contentsMargins(),QMargins());
        first.showNormal();
        QTRY_VERIFY(caption->isVisible());
        // Draft edits and Defaults do not mutate a running window before Apply.
        auto *page = settings->createSettingsWidget(nullptr,[]{});
        auto *option = page->findChild<QCheckBox *>(QStringLiteral("windowsStyleTitleBar"));
        QVERIFY(option && option->isChecked());
        option->setChecked(false);
        delete page;
        QVERIFY(caption->isVisible());
        page = settings->createSettingsWidget(nullptr,[]{});
        option = page->findChild<QCheckBox *>(QStringLiteral("windowsStyleTitleBar"));
        QVERIFY(option->isChecked());
        for (bool enabled : {false,true,false,true}) {
            option->setChecked(enabled);
            QVERIFY(settings->applySettings(page));
            QTRY_COMPARE(first.windowFlags().testFlag(Qt::FramelessWindowHint),enabled);
            QTRY_COMPARE(caption->isVisible(),enabled);
            QTRY_COMPARE(second.windowFlags().testFlag(Qt::FramelessWindowHint),enabled);
            QVERIFY(first.isVisible());
            QCOMPARE(first.menuBar(),menu);
            QCOMPARE(first.findChildren<QWidget *>(QStringLiteral("windowsTitleBar")).size(),1);
            if (!enabled) QCOMPARE(first.contentsMargins(),QMargins());
        }
        option->setChecked(false);
        QVERIFY(settings->applySettings(page));
        QTRY_VERIFY(caption->isHidden());
        settings->restoreDefaults(page);
        QVERIFY(option->isChecked());
        QVERIFY(caption->isHidden());
        QVERIFY(settings->applySettings(page));
        QTRY_VERIFY(caption->isVisible());
        delete page;
        {
            WinixExplorerSettingsDialog dialog(QUrl::fromLocalFile(m_files.path()), &first);
            dialog.show();
            QVERIFY(QTest::qWaitForWindowExposed(&dialog));
            auto *hosted = dialog.findChild<QWidget *>(QStringLiteral("experienceSettingsPage"));
            QVERIFY(hosted);
            auto *choice = hosted->findChild<QCheckBox *>(QStringLiteral("windowsStyleTitleBar"));
            QVERIFY(choice);
            for(bool enabled : {false,true}) {
                choice->setChecked(enabled);
                QVERIFY(settings->applySettings(hosted));
                QTRY_COMPARE(caption->isVisible(),enabled);
                QVERIFY(dialog.isVisible());
            }
            dialog.reject();
        }
        const auto output = qEnvironmentVariable("WINIX_TITLEBAR_SHOTS");
        if (!output.isEmpty()) { QDir().mkpath(output); first.grab().save(output+QStringLiteral("/explorer-ltr.png")); }
        QApplication::setLayoutDirection(Qt::RightToLeft);
        QTest::qWait(50);
        QCOMPARE(close->geometry().right(),caption->width()-1);
        first.setWindowTitle(QStringLiteral("A long window title with العربية and <literal> text"));
        QTRY_COMPARE(caption->accessibleName(),first.windowTitle());
        if (!output.isEmpty()) first.grab().save(output+QStringLiteral("/explorer.png"));
        QApplication::setLayoutDirection(Qt::LeftToRight);
        QTest::mouseClick(close,Qt::LeftButton);
        QTRY_VERIFY(!first.isVisible());
    }
};
QTEST_MAIN(WindowTitleBarTest)
#include "windowtitlebartest.moc"
