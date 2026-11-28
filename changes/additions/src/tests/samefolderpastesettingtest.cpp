// SPDX-License-Identifier: GPL-2.0-or-later
#include "appidentity.h"
#include "winixexplorermainwindow.h"
#include "winixexplorerviewcontainer.h"
#include "settings/winixexplorersettingsdialog.h"
#include "views/winixexplorerview.h"

#include <KActionCollection>
#include <KConfigGroup>
#include <KContextualHelpButton>
#include <KIO/FileUndoManager>
#include <KIO/RenameDialog>
#include <KLocalizedString>
#include <KPageWidget>
#include <KPageWidgetModel>
#include <KSharedConfig>

#include <QAbstractSpinBox>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QIcon>
#include <QLabel>
#include <QMimeData>
#include <QPointer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QPushButton>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTabWidget>
#include <QTimer>

#include <memory>

class SameFolderPasteSettingTest : public QObject
{
    Q_OBJECT
    const bool m_expected = qEnvironmentVariableIsSet("WINIX_EXPECT_COPY_NAMING_SETTING");
    std::unique_ptr<QTemporaryDir> m_directory;
    int m_conflicts = 0;

    static KConfigGroup group()
    {
        return KConfigGroup(KSharedConfig::openConfig(WinixExplorer::AppIdentity::configFile), QStringLiteral("ExplorerExperience"));
    }
    QString path(const QString &name) const { return m_directory->filePath(name); }
    static QByteArray contents(const QString &name)
    {
        QFile file(name);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }
    bool eventFilter(QObject *object, QEvent *event) override
    {
        if (event->type() == QEvent::Show) {
            if (auto *dialog = qobject_cast<KIO::RenameDialog *>(object)) {
                ++m_conflicts;
                QTimer::singleShot(0, dialog, &KIO::RenameDialog::cancelPressed);
            }
        }
        return false;
    }
    void show(WinixExplorerMainWindow &window)
    {
        window.openDirectories({QUrl::fromLocalFile(m_directory->path())}, false);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE(window.activeViewContainer()->view()->url(), QUrl::fromLocalFile(m_directory->path()));
        QTRY_VERIFY(window.activeViewContainer()->view()->itemsCount() >= 1);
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
        return dialog->findChild<QCheckBox *>(QStringLiteral("autoNameSameFolderCopies"));
    }
    void checkPaste(WinixExplorerMainWindow &window, bool automatic, const QString &copy = {})
    {
        auto *view = window.activeViewContainer()->view();
        QTRY_COMPARE(view->url(), QUrl::fromLocalFile(m_directory->path()));
        QTRY_VERIFY(view->itemsCount() >= 1);
        const auto before = QDir(m_directory->path()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot);
        const int conflicts = m_conflicts;
        auto *mime = new QMimeData;
        mime->setUrls({QUrl::fromLocalFile(path(QStringLiteral("example.txt")))});
        QApplication::clipboard()->setMimeData(mime);
        QSignalSpy finished(KIO::FileUndoManager::self(), &KIO::FileUndoManager::jobRecordingFinished);
        view->paste();
        if (automatic) {
            QTRY_COMPARE(finished.size(), 1);
            QCOMPARE(m_conflicts, conflicts);
            QCOMPARE(contents(path(copy)), QByteArray("example"));
        } else {
            QTRY_COMPARE(m_conflicts, conflicts + 1);
            QTest::qWait(50); // Allow the native cancellation to finish without an undo entry.
            QCOMPARE(finished.size(), 0);
            QCOMPARE(QDir(m_directory->path()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot), before);
        }
        QCOMPARE(contents(path(QStringLiteral("example.txt"))), QByteArray("example"));
    }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(!qEnvironmentVariableIsSet("WINIX_COPY_NAMING_TEST_PROFILE"));
        QCoreApplication::setApplicationName(WinixExplorer::AppIdentity::name);
        QApplication::setApplicationDisplayName(QStringLiteral("Winix Explorer"));
        KLocalizedString::setApplicationDomain("winixexplorer");
        qApp->installEventFilter(this);
    }
    void init()
    {
        if (!qEnvironmentVariableIsSet("WINIX_COPY_NAMING_RESTART")) {
            auto settings = group();
            for (const auto *key : {"AutoNameSameFolderCopies", "DisableSelectionMode", "AltDoubleClickProperties", "FullIconSelection"}) settings.deleteEntry(key);
            QVERIFY(settings.sync());
        }
        m_conflicts = 0;
        m_directory = std::make_unique<QTemporaryDir>();
        QVERIFY(m_directory->isValid());
        QFile file(path(QStringLiteral("example.txt")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("example"), 7);
    }
    void cleanup()
    {
        QApplication::clipboard()->clear();
        m_directory.reset();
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
        const auto previousPalette = QApplication::palette();
        const auto previousDirection = QApplication::layoutDirection();
        const auto previousTheme = QIcon::themeName();
        const auto restore = qScopeGuard([&] {
            QApplication::setPalette(previousPalette);
            QApplication::setLayoutDirection(previousDirection);
            QIcon::setThemeName(previousTheme);
        });
        if (dark) {
            auto palette = previousPalette;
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
            QCOMPARE(tabs->tabText(tabs->currentIndex()), QStringLiteral("Experience"));
            QVERIFY(option(dialog)->isChecked());
            QVERIFY(option(dialog)->isEnabled());
            QCOMPARE(option(dialog)->text(), QStringLiteral("Automatically name copies in the same folder"));
            auto *help = dialog->findChild<KContextualHelpButton *>(QStringLiteral("autoNameSameFolderCopiesHelp"));
            auto *reference = dialog->findChild<KContextualHelpButton *>(QStringLiteral("disableSelectionModeHelp"));
            QVERIFY(help && help->isVisible() && reference);
            QVERIFY(!help->icon().isNull());
            QCOMPARE(help->icon().pixmap(32).toImage(), reference->icon().pixmap(32).toImage());
            QVERIFY(help->contextualHelpText().contains(QStringLiteral("different folders")));
            QVERIFY(!help->accessibleName().isEmpty());
            QVERIFY(!dialog->button(QDialogButtonBox::Apply)->isEnabled());
            QVERIFY(!group().hasKey("AutoNameSameFolderCopies"));
            const auto shots = qEnvironmentVariable("WINIX_COPY_NAMING_SHOTS");
            if (!shots.isEmpty()) {
                QVERIFY(QDir().mkpath(shots));
                dialog->resize(920, 560);
                QTest::qWait(30);
                QVERIFY(dialog->grab().save(shots + (dark ? QStringLiteral("/dark") : QStringLiteral("/light"))
                                           + (rtl ? QStringLiteral("-rtl.png") : QStringLiteral("-ltr.png"))));
            }
        }
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
    }
    void applyCancelDefaultsAndLivePastes()
    {
        if (!m_expected) QSKIP("Copy-naming settings provider absent");
        WinixExplorerMainWindow window;
        show(window);
        WinixExplorerMainWindow other;
        show(other);
        QPointer<WinixExplorerSettingsDialog> dialog = open(window);
        QVERIFY(option(dialog) && option(dialog)->isChecked());
        option(dialog)->setChecked(false);
        QVERIFY(dialog->button(QDialogButtonBox::Apply)->isEnabled());
        checkPaste(window, true, QStringLiteral("example - Copy.txt"));
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(group().readEntry("AutoNameSameFolderCopies", true));

        dialog = open(window);
        option(dialog)->setChecked(false);
        dialog->button(QDialogButtonBox::Apply)->click();
        QVERIFY(dialog && dialog->isVisible());
        QVERIFY(!dialog->button(QDialogButtonBox::Apply)->isEnabled());
        QVERIFY(!group().readEntry("AutoNameSameFolderCopies", true));
        checkPaste(window, false);
        checkPaste(other, false);

        QProcess restarted;
        auto environment = QProcessEnvironment::systemEnvironment();
        environment.insert(QStringLiteral("WINIX_COPY_NAMING_RESTART"), QStringLiteral("1"));
        restarted.setProcessEnvironment(environment);
        restarted.start(QCoreApplication::applicationFilePath(), {QStringLiteral("savedPreference")});
        QVERIFY(restarted.waitForFinished(20000));
        QVERIFY2(restarted.exitCode() == 0, restarted.readAllStandardOutput().constData());

        dialog->button(QDialogButtonBox::RestoreDefaults)->click();
        QVERIFY(option(dialog)->isChecked());
        checkPaste(other, false);
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(!group().readEntry("AutoNameSameFolderCopies", true));

        dialog = open(window);
        QVERIFY(!option(dialog)->isChecked());
        dialog->button(QDialogButtonBox::RestoreDefaults)->click();
        dialog->button(QDialogButtonBox::Ok)->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(group().readEntry("AutoNameSameFolderCopies", false));
        checkPaste(window, true, QStringLiteral("example - Copy (2).txt"));
        checkPaste(other, true, QStringLiteral("example - Copy (3).txt"));
    }
    void savedPreference()
    {
        if (!qEnvironmentVariableIsSet("WINIX_COPY_NAMING_RESTART")) QSKIP("Persistence subprocess only");
        QVERIFY(!group().readEntry("AutoNameSameFolderCopies", true));
        WinixExplorerMainWindow window;
        show(window);
        QPointer<WinixExplorerSettingsDialog> dialog = open(window);
        QVERIFY(option(dialog) && !option(dialog)->isChecked());
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
        checkPaste(window, false);
    }
    void independentOptions()
    {
        if (!m_expected) QSKIP("Copy-naming settings provider absent");
        auto settings = group();
        settings.writeEntry("DisableSelectionMode", false);
        settings.writeEntry("AltDoubleClickProperties", false);
        settings.writeEntry("FullIconSelection", false);
        QVERIFY(settings.sync());
        WinixExplorerMainWindow window;
        show(window);
        QPointer<WinixExplorerSettingsDialog> dialog = open(window);
        option(dialog)->setChecked(false);
        dialog->button(QDialogButtonBox::Apply)->click();
        for (const auto *key : {"DisableSelectionMode", "AltDoubleClickProperties", "FullIconSelection", "AutoNameSameFolderCopies"}) QVERIFY(!group().readEntry(key, true));
        // Applying a different checkbox must preserve externally updated choices.
        settings.writeEntry("DisableSelectionMode", true);
        settings.writeEntry("AltDoubleClickProperties", true);
        settings.writeEntry("FullIconSelection", true);
        QVERIFY(settings.sync());
        option(dialog)->setChecked(true);
        dialog->button(QDialogButtonBox::Apply)->click();
        for (const auto *key : {"DisableSelectionMode", "AltDoubleClickProperties", "FullIconSelection", "AutoNameSameFolderCopies"}) QVERIFY(group().readEntry(key, false));
        dialog->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
    }
    void failedSaveKeepsOldBehavior()
    {
        if (!m_expected) QSKIP("Copy-naming settings provider absent");
        auto settings = group();
        settings.writeEntry("AutoNameSameFolderCopies", true);
        QVERIFY(settings.sync());
        WinixExplorerMainWindow window;
        show(window);
        QPointer<WinixExplorerSettingsDialog> dialog = open(window);
        const auto fileName = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + QLatin1Char('/') + settings.config()->name();
        const auto permissions = QFile::permissions(fileName);
        const auto restore = qScopeGuard([&] { QFile::setPermissions(fileName, permissions); });
        QVERIFY(QFile::setPermissions(fileName, QFile::ReadOwner | QFile::ReadGroup | QFile::ReadOther));
        option(dialog)->setChecked(false);
        dialog->button(QDialogButtonBox::Ok)->click();
        QVERIFY(dialog && dialog->isVisible());
        QCOMPARE(dialog->currentPage()->name(), QStringLiteral("Winix"));
        auto *tabs = dialog->findChild<QTabWidget *>(QStringLiteral("winixSettingsTabs"));
        QCOMPARE(tabs->tabText(tabs->currentIndex()), QStringLiteral("Experience"));
        auto *error = dialog->findChild<QLabel *>(QStringLiteral("experienceSettingsError"));
        QVERIFY(error && error->isVisible());
        QVERIFY(group().readEntry("AutoNameSameFolderCopies", false));
        checkPaste(window, true, QStringLiteral("example - Copy.txt"));
        QVERIFY(QFile::setPermissions(fileName, permissions));
        dialog->button(QDialogButtonBox::Ok)->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(!group().readEntry("AutoNameSameFolderCopies", true));
        checkPaste(window, false);
    }
    void crossDirectoryConflict_data()
    {
        QTest::addColumn<bool>("enabled");
        QTest::newRow("enabled") << true;
        QTest::newRow("disabled") << false;
    }
    void crossDirectoryConflict()
    {
        QFETCH(bool, enabled);
        WinixExplorerMainWindow window;
        show(window);
        if (m_expected) {
            QPointer<WinixExplorerSettingsDialog> dialog = open(window);
            option(dialog)->setChecked(enabled);
            dialog->button(QDialogButtonBox::Ok)->click();
            QTRY_VERIFY(dialog.isNull());
        }
        QTemporaryDir other;
        QFile source(other.filePath(QStringLiteral("example.txt")));
        QVERIFY(source.open(QIODevice::WriteOnly));
        QCOMPARE(source.write("foreign"), 7);
        source.close();
        auto *mime = new QMimeData;
        mime->setUrls({QUrl::fromLocalFile(source.fileName())});
        QApplication::clipboard()->setMimeData(mime);
        window.activeViewContainer()->view()->paste();
        QTRY_COMPARE(m_conflicts, 1);
        QTest::qWait(50);
        QCOMPARE(contents(path(QStringLiteral("example.txt"))), QByteArray("example"));
        QVERIFY(!QFile::exists(path(QStringLiteral("example - Copy.txt"))));
    }
};

QTEST_MAIN(SameFolderPasteSettingTest)
#include "samefolderpastesettingtest.moc"
