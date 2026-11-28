// SPDX-License-Identifier: GPL-2.0-or-later
#include "winixexplorermainwindow.h"
#include "winixexplorernewfilemenu.h"
#include "winixexplorerviewcontainer.h"
#include "winixexplorer_generalsettings.h"
#include "kitemviews/private/kitemlistroleeditor.h"
#include "plugins/contextmenuhost.h"
#include "plugins/explorerexperiencehost.h"

#include <KActionCollection>
#include <KIO/FileUndoManager>
#include <KIO/AskUserActionInterface>
#include <QApplication>
#include <QDialog>
#include <QFile>
#include <QMenu>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTextCursor>
#include <QTimer>

namespace
{
KItemListRoleEditor *editor(QWidget &window)
{
    for (auto *edit : window.findChildren<KItemListRoleEditor *>()) {
        if (edit->isVisible()) {
            return edit;
        }
    }
    return nullptr;
}

bool writeFile(const QString &path, const QByteArray &data)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
}

QByteArray contents(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

class DialogWatch : public QObject
{
public:
    int shown = 0;
    bool eventFilter(QObject *object, QEvent *event) override
    {
        if (event->type() == QEvent::Show && qobject_cast<QDialog *>(object)) {
            ++shown;
        }
        return false;
    }
};

class UndoInTest : public KIO::FileUndoManager::UiInterface
{
    void virtual_hook(int id, void *data) override
    {
        if (id == HookGetAskUserActionInterface) {
            *static_cast<KIO::AskUserActionInterface **>(data) = nullptr;
        } else {
            UiInterface::virtual_hook(id, data);
        }
    }
};
}

class InlineCreationTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void initTestCase()
    {
        QCOMPARE(WinixExplorer::ExplorerExperience::usesInlineNewItemNaming(), qEnvironmentVariableIsSet("EXPECT_INLINE_CREATION"));
        WinixExplorer::ContextMenu::install(*qApp, false);
    }

    void optionalPlugin()
    {
        if (WinixExplorer::ExplorerExperience::usesInlineNewItemNaming()) {
            return;
        }
        QTemporaryDir directory;
        WinixExplorerNewFileMenu menu(nullptr, nullptr, nullptr);
        menu.setWorkingDirectory(QUrl::fromLocalFile(directory.path()));
        menu.createDirectory();
        QDialog *dialog = nullptr;
        QTRY_VERIFY(([&] {
            for (auto *widget : QApplication::topLevelWidgets()) {
                if (auto *candidate = qobject_cast<QDialog *>(widget); candidate && candidate->isVisible()) {
                    dialog = candidate;
                    return true;
                }
            }
            return false;
        })());
        dialog->reject();
        QCOMPARE(QDir(directory.path()).entryList(QDir::NoDotAndDotDot | QDir::AllEntries).size(), 0);
    }

    void namingInEveryLayout_data()
    {
        QTest::addColumn<int>("mode");
        QTest::addColumn<bool>("extensions");
        for (int mode = WinixExplorerView::IconsView; mode <= WinixExplorerView::ContentView; ++mode) {
            for (bool extensions : {false, true}) {
                QTest::newRow(qPrintable(QStringLiteral("mode-%1-extensions-%2").arg(mode).arg(extensions))) << mode << extensions;
            }
        }
    }

    void namingInEveryLayout()
    {
        if (!WinixExplorer::ExplorerExperience::usesInlineNewItemNaming()) {
            QSKIP("Explorer Experience is optional.");
        }
        QFETCH(int, mode);
        QFETCH(bool, extensions);
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QVERIFY(QDir(directory.path()).mkdir(QStringLiteral("New folder")));
        QVERIFY(QDir(directory.path()).mkdir(QStringLiteral("New folder (1)")));
        QVERIFY(writeFile(directory.filePath(QStringLiteral("New Text Document.txt")), "keep-zero"));
        QVERIFY(writeFile(directory.filePath(QStringLiteral("New Text Document (1).txt")), "keep-one"));

        // New-item naming is always inline, even if regular Rename uses dialogs.
        GeneralSettings::setRenameInline(false);
        WinixExplorerMainWindow window;
        window.openDirectories({QUrl::fromLocalFile(directory.path())}, false);
        window.resize(1100, 780);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *view = window.activeViewContainer()->view();
        QTRY_COMPARE(view->itemsCount(), 4);
        view->setViewMode(static_cast<WinixExplorerView::Mode>(mode));
        GeneralSettings::setShowFileNameExtensions(extensions);
        view->readSettings();
        DialogWatch dialogs;
        qApp->installEventFilter(&dialogs);
        QSignalSpy folders(window.newFileMenu(), &WinixExplorerNewFileMenu::directoryCreated);
        window.actionCollection()->action(QStringLiteral("create_dir"))->trigger();
        QTRY_COMPARE(folders.size(), 1);
        QTRY_VERIFY(editor(window));
        QCOMPARE(folders.first().first().toUrl().fileName(), QStringLiteral("New folder (2)"));
        QCOMPARE(editor(window)->textCursor().selectedText(), QStringLiteral("New folder (2)"));
        QTest::keyClick(editor(window), Qt::Key_Escape);
        QTRY_VERIFY(!editor(window));
        QVERIFY(QFileInfo::exists(directory.filePath(QStringLiteral("New folder (2)"))));

        QSignalSpy files(window.newFileMenu(), &WinixExplorerNewFileMenu::fileCreated);
        QTRY_VERIFY(window.actionCollection()->action(QStringLiteral("create_file"))->isEnabled());
        window.actionCollection()->action(QStringLiteral("create_file"))->trigger();
        QTRY_COMPARE(files.size(), 1);
        QTRY_VERIFY(editor(window));
        QCOMPARE(files.first().first().toUrl().fileName(), QStringLiteral("New Text Document (2).txt"));
        QCOMPARE(editor(window)->toPlainText(), QStringLiteral("New Text Document (2).txt"));
        QCOMPARE(editor(window)->textCursor().selectedText(), QStringLiteral("New Text Document (2)"));
        const QString shots = qEnvironmentVariable("INLINE_CREATION_SHOTS");
        if (!shots.isEmpty() && extensions) {
            QDir().mkpath(shots);
            window.grab().save(shots + QStringLiteral("/layout-%1.png").arg(mode));
        }
        QTest::keyClicks(editor(window), "My document");
        QTest::keyClick(editor(window), Qt::Key_Return);
        QTRY_VERIFY(QFileInfo::exists(directory.filePath(QStringLiteral("My document.txt"))));
        QVERIFY(!QFileInfo::exists(directory.filePath(QStringLiteral("New Text Document (2).txt"))));
        QCOMPARE(contents(directory.filePath(QStringLiteral("New Text Document.txt"))), QByteArray("keep-zero"));
        QCOMPARE(contents(directory.filePath(QStringLiteral("New Text Document (1).txt"))), QByteArray("keep-one"));
        QCOMPARE(dialogs.shown, 0);
        qApp->removeEventFilter(&dialogs);
    }

    void templateContentsAndConcurrentCollision()
    {
        if (!WinixExplorer::ExplorerExperience::usesInlineNewItemNaming()) {
            QSKIP("Explorer Experience is optional.");
        }
        QTemporaryDir directory;
        QTemporaryDir templates;
        const QString source = templates.filePath(QStringLiteral("test.tar.gz"));
        QVERIFY(writeFile(source, "template payload"));
        WinixExplorerNewFileMenu first(nullptr, nullptr, nullptr), second(nullptr, nullptr, nullptr);
        first.setWorkingDirectory(QUrl::fromLocalFile(directory.path()));
        second.setWorkingDirectory(first.workingDirectory());
        QSignalSpy one(&first, &WinixExplorerNewFileMenu::fileCreated), two(&second, &WinixExplorerNewFileMenu::fileCreated);
        QVERIFY(first.createFileFromTemplate(source, QStringLiteral("New archive.tar.gz")));
        QVERIFY(second.createFileFromTemplate(source, QStringLiteral("New archive.tar.gz")));
        QTRY_COMPARE(one.size(), 1);
        QTRY_COMPARE(two.size(), 1);
        QCOMPARE(contents(directory.filePath(QStringLiteral("New archive.tar.gz"))), QByteArray("template payload"));
        QCOMPARE(contents(directory.filePath(QStringLiteral("New archive (1).tar.gz"))), QByteArray("template payload"));
        QVERIFY(KIO::FileUndoManager::self()->isUndoAvailable());
        // Native Undo deliberately confirms deletion. This temporary fixture
        // accepts the operation so the test can verify the actual KIO result.
        KIO::FileUndoManager::self()->setUiInterface(new UndoInTest);
        KIO::FileUndoManager::self()->undo();
        QTRY_COMPARE(QDir(directory.path()).entryList(QDir::Files).size(), 1);

        // Failure unwinds the running flag and allows another attempt.
        QSignalSpy errors(&first, &WinixExplorerNewFileMenu::errorMessage);
        QVERIFY(first.createFileFromTemplate(templates.filePath(QStringLiteral("missing")), QStringLiteral("New missing.bin")));
        QTRY_COMPARE(errors.size(), 1);
        QVERIFY(!first.isCreateFileRunning());
        QVERIFY(first.createFileFromTemplate(source, QStringLiteral("New retry.tar.gz")));
        QTRY_COMPARE(one.size(), 2);
        QCOMPARE(contents(directory.filePath(QStringLiteral("New retry.tar.gz"))), QByteArray("template payload"));
    }

    void htmlAndOfficeTemplates()
    {
        if (!WinixExplorer::ExplorerExperience::usesInlineNewItemNaming()) {
            QSKIP("Explorer Experience is optional.");
        }
        QTemporaryDir directory;
        WinixExplorerMainWindow window;
        window.openDirectories({QUrl::fromLocalFile(directory.path())}, false);
        window.resize(1100, 780);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_VERIFY(window.activeViewContainer()->view()->isFolderWritable());
        auto *menu = window.newFileMenu();
        QVERIFY(QMetaObject::invokeMethod(&window, "updateNewMenu", Qt::DirectConnection));
        DialogWatch dialogs;
        qApp->installEventFilter(&dialogs);
        QAction *html = nullptr;
        for (auto *action : menu->menu()->actions()) {
            if (action->text().contains(QLatin1String("HTML"))) {
                html = action;
            }
        }
        QVERIFY(html);
        QSignalSpy files(menu, &WinixExplorerNewFileMenu::fileCreated);
        html->trigger();
        QTRY_COMPARE(files.size(), 1);
        QTRY_VERIFY(editor(window));
        const QUrl htmlFile = files.first().first().toUrl();
        QVERIFY(htmlFile.fileName().endsWith(QLatin1String(".html")));
        QVERIFY(!contents(htmlFile.toLocalFile()).isEmpty());
        QTest::keyClick(editor(window), Qt::Key_Escape);
        QTRY_VERIFY(!editor(window));

        // Office templates are supplied by the independent Context Menu plugin.
        if (qApp->property(WinixExplorer::ContextMenu::instanceProperty).isValid()) {
            WinixExplorer::ContextMenu::mark(*menu->menu(), "A1.new");
            menu->menu()->setProperty(WinixExplorer::ContextMenu::newFileMenuProperty, QVariant::fromValue<QObject *>(menu));
            for (const auto &extension : {QStringLiteral(".docx"), QStringLiteral(".pptx"), QStringLiteral(".xlsx")}) {
                menu->menu()->popup(QPoint(100, 100));
                QAction *office = nullptr;
                for (auto *action : menu->menu()->actions()) {
                    if (action->text().contains(extension)) {
                        office = action;
                        break;
                    }
                }
                QVERIFY2(office, qPrintable(extension));
                const int count = files.size();
                office->trigger();
                menu->menu()->close();
                QTRY_COMPARE(files.size(), count + 1);
                QTRY_VERIFY(editor(window));
                const auto url = files.last().first().toUrl();
                QVERIFY(url.fileName().endsWith(extension));
                QVERIFY(contents(url.toLocalFile()).startsWith("PK"));
                QVERIFY(!editor(window)->textCursor().selectedText().endsWith(extension));
                QTest::keyClick(editor(window), Qt::Key_Escape);
                QTRY_VERIFY(!editor(window));
            }
        }
        QCOMPARE(dialogs.shown, 0);
        qApp->removeEventFilter(&dialogs);
    }
};

QTEST_MAIN(InlineCreationTest)
#include "inlinecreationtest.moc"
