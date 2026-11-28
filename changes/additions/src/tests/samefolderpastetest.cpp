// SPDX-License-Identifier: GPL-2.0-or-later
#include "winixexplorermainwindow.h"
#include "winixexplorerviewcontainer.h"
#include "views/winixexplorerview.h"

#include <KActionCollection>
#include <KIO/FileUndoManager>
#include <KIO/Paste>
#include <KIO/RenameDialog>
#include <KIO/WidgetsAskUserActionHandler>
#include <KStandardAction>

#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QMimeData>
#include <QInputDialog>
#include <QPointer>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

#include <memory>

namespace
{
bool writeFile(const QString &path, const QByteArray &bytes = "original\n")
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

QByteArray contents(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

class ConflictWatch : public QObject
{
public:
    int shown = 0;
    int rawDataShown = 0;
    bool skip = false;
    bool eventFilter(QObject *object, QEvent *event) override
    {
        if (event->type() == QEvent::Show) {
            if (auto *dialog = qobject_cast<KIO::RenameDialog *>(object)) {
                ++shown;
                QTimer::singleShot(0, dialog, skip ? &KIO::RenameDialog::skipPressed : &KIO::RenameDialog::cancelPressed);
            } else if (auto *dialog = qobject_cast<QInputDialog *>(object)) {
                ++rawDataShown;
                QTimer::singleShot(0, dialog, &QDialog::reject);
            }
        }
        return false;
    }
};

class UndoConfirmation final : public KIO::WidgetsAskUserActionHandler
{
public:
    void askUserDelete(const QList<QUrl> &urls, DeletionType type, ConfirmationType, QWidget *parent) override
    {
        Q_EMIT askUserDeleteResult(true, urls, type, parent);
    }
};

class UndoUi final : public KIO::FileUndoManager::UiInterface
{
public:
    void virtual_hook(int id, void *data) override
    {
        if (id == HookGetAskUserActionInterface) {
            *static_cast<KIO::AskUserActionInterface **>(data) = &m_confirmation;
        } else {
            UiInterface::virtual_hook(id, data);
        }
    }
private:
    UndoConfirmation m_confirmation;
};
}

class SameFolderPasteTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        m_experience = qEnvironmentVariableIsSet("EXPECT_SAME_FOLDER_PASTE");
        qApp->installEventFilter(&m_conflicts);
    }

    void init()
    {
        m_directory = std::make_unique<QTemporaryDir>();
        QVERIFY(m_directory->isValid());
        m_conflicts.shown = 0;
        m_conflicts.rawDataShown = 0;
        m_conflicts.skip = false;
        m_window = std::make_unique<WinixExplorerMainWindow>();
        KIO::FileUndoManager::self()->setUiInterface(new UndoUi);
        KIO::FileUndoManager::self()->uiInterface()->setShowProgressInfo(false);
        m_window->openDirectories({QUrl::fromLocalFile(m_directory->path())}, false);
        m_window->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
        view()->setHiddenFilesShown(true);
        QTRY_COMPARE(view()->url(), QUrl::fromLocalFile(m_directory->path()));
        QTRY_COMPARE(view()->itemsCount(), 0);
    }

    void cleanup()
    {
        m_window.reset();
        QApplication::clipboard()->clear();
        m_directory.reset();
    }

    void optionalPlugin()
    {
        QVERIFY(writeFile(path("native.txt")));
        clipboard({path("native.txt")});
        QSignalSpy finished(KIO::FileUndoManager::self(), &KIO::FileUndoManager::jobRecordingFinished);
        // The same action is used by the shortcut, Ribbon and context menu.
        auto *paste = m_window->actionCollection()->action(KStandardAction::name(KStandardAction::Paste));
        QVERIFY(paste);
        QTRY_VERIFY(paste->isEnabled());
        paste->trigger();
        if (m_experience) {
            QTRY_COMPARE(finished.size(), 1);
        } else {
            QTRY_COMPARE(m_conflicts.shown, 1);
            QTest::qWait(50); // Let the queued native cancellation finish.
        }
        QCOMPARE(m_conflicts.shown, m_experience ? 0 : 1);
        QCOMPARE(QFile::exists(path("native - Copy.txt")), m_experience);
        QCOMPARE(contents(path("native.txt")), QByteArray("original\n"));
    }

    void windowsNames_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("directory");
        QTest::addColumn<QStringList>("copies");
        const auto row = [](const char *tag, const QString &name, bool directory, const QStringList &copies) {
            QTest::newRow(tag) << name << directory << copies;
        };
        row("file", "report.txt", false, {"report - Copy.txt", "report - Copy (2).txt", "report - Copy (3).txt"});
        row("last-extension", "archive.tar.gz", false, {"archive.tar - Copy.gz", "archive.tar - Copy (2).gz", "archive.tar - Copy (3).gz"});
        row("no-extension", "README", false, {"README - Copy", "README - Copy (2)", "README - Copy (3)"});
        row("dotfile", ".env", false, {" - Copy.env", " - Copy (2).env", " - Copy (3).env"});
        row("hidden-extension", ".config.json", false, {".config - Copy.json", ".config - Copy (2).json", ".config - Copy (3).json"});
        row("copy-of-copy", "report - Copy.txt", false, {"report - Copy - Copy.txt", "report - Copy - Copy (2).txt", "report - Copy - Copy (3).txt"});
        row("copy-of-numbered-copy", "report - Copy (2).txt", false, {"report - Copy (2) - Copy.txt", "report - Copy (3) - Copy.txt", "report - Copy (4) - Copy.txt"});
        row("number", "file (4).txt", false, {"file (4) - Copy.txt", "file (5) - Copy.txt", "file (6) - Copy.txt"});
        row("first-number", "file (4) other (9).txt", false, {"file (4) other (9) - Copy.txt", "file (5) other (9) - Copy.txt", "file (6) other (9) - Copy.txt"});
        row("leading-zero", "file (01).txt", false, {"file (01) - Copy.txt", "file (2) - Copy.txt", "file (3) - Copy.txt"});
        row("non-number", "file (x).txt", false, {"file (x) - Copy.txt", "file (x) - Copy (2).txt", "file (x) - Copy (3).txt"});
        row("folder", "Project", true, {"Project - Copy", "Project - Copy (2)", "Project - Copy (3)"});
        row("dotted-folder", "Project.v1", true, {"Project.v1 - Copy", "Project.v1 - Copy (2)", "Project.v1 - Copy (3)"});
        row("numbered-folder", "Project (2)", true, {"Project (2) - Copy", "Project (3) - Copy", "Project (4) - Copy"});
        row("unicode", QString::fromUtf8("تقرير # 100%.TXT"), false,
            {QString::fromUtf8("تقرير # 100% - Copy.TXT"), QString::fromUtf8("تقرير # 100% - Copy (2).TXT"), QString::fromUtf8("تقرير # 100% - Copy (3).TXT")});
    }

    void windowsNames()
    {
        if (!m_experience) QSKIP("Optional paste policy absent");
        QFETCH(QString, name);
        QFETCH(bool, directory);
        QFETCH(QStringList, copies);
        const QString original = m_directory->filePath(name);
        if (directory) {
            QVERIFY(QDir().mkpath(original + "/nested/empty"));
            QVERIFY(writeFile(original + "/nested/child.txt"));
        } else {
            QVERIFY(writeFile(original));
        }
        QTRY_COMPARE(view()->itemsCount(), 1);
        clipboard({original});
        const auto urls = QApplication::clipboard()->mimeData()->urls();
        QSignalSpy finished(KIO::FileUndoManager::self(), &KIO::FileUndoManager::jobRecordingFinished);
        for (int i = 0; i < copies.size(); ++i) {
            QCOMPARE(view()->url(), QUrl::fromLocalFile(m_directory->path()));
            view()->paste();
            QTRY_COMPARE(finished.size(), i + 1);
            const QString copy = m_directory->filePath(copies[i]);
            QVERIFY2(QFile::exists(copy), qPrintable(copy));
            QCOMPARE(contents(directory ? copy + "/nested/child.txt" : copy), QByteArray("original\n"));
            if (directory) QVERIFY(QFileInfo(copy + "/nested/empty").isDir());
            QTRY_COMPARE(view()->itemsCount(), i + 2);
        }
        QCOMPARE(m_conflicts.shown, 0);
        QCOMPARE(QApplication::clipboard()->mimeData()->urls(), urls);
        QCOMPARE(contents(directory ? original + "/nested/child.txt" : original), QByteArray("original\n"));
    }

    void multipleItemsAndUndo()
    {
        if (!m_experience) QSKIP("Optional paste policy absent");
        QVERIFY(writeFile(path("one.txt")));
        QVERIFY(writeFile(path("two.txt")));
        QVERIFY(QDir().mkpath(path("folder/empty")));
        QVERIFY(writeFile(path("folder/child.txt")));
        clipboard({path("one.txt"), path("two.txt"), path("folder")});
        QSignalSpy finished(KIO::FileUndoManager::self(), &KIO::FileUndoManager::jobRecordingFinished);
        view()->paste();
        QTRY_COMPARE(finished.size(), 1);
        QCOMPARE(contents(path("one - Copy.txt")), QByteArray("original\n"));
        QCOMPARE(contents(path("two - Copy.txt")), QByteArray("original\n"));
        QCOMPARE(contents(path("folder - Copy/child.txt")), QByteArray("original\n"));
        QTRY_COMPARE(view()->selectedItemsCount(), 3);
        QSignalSpy undone(KIO::FileUndoManager::self(), &KIO::FileUndoManager::undoJobFinished);
        KIO::FileUndoManager::self()->undo();
        QTRY_COMPARE(undone.size(), 1);
        QVERIFY(!QFile::exists(path("one - Copy.txt")));
        QVERIFY(!QFile::exists(path("two - Copy.txt")));
        QVERIFY(!QFile::exists(path("folder - Copy")));
        QCOMPARE(contents(path("one.txt")), QByteArray("original\n"));
        QCOMPARE(contents(path("folder/child.txt")), QByteArray("original\n"));
        QCOMPARE(m_conflicts.shown, 0);
    }

    void occupiedNamesAndGap()
    {
        if (!m_experience) QSKIP("Optional paste policy absent");
        QVERIFY(writeFile(path("report.txt")));
        QVERIFY(QDir().mkdir(path("report - Copy.txt")));
        QVERIFY(writeFile(path("report - Copy (2).txt"), "keep 2"));
        QVERIFY(writeFile(path("report - Copy (4).txt"), "keep 4"));
        clipboard({path("report.txt")});
        QSignalSpy finished(KIO::FileUndoManager::self(), &KIO::FileUndoManager::jobRecordingFinished);
        view()->paste();
        QTRY_COMPARE(finished.size(), 1);
        QCOMPARE(contents(path("report - Copy (3).txt")), QByteArray("original\n"));
        QVERIFY(QFileInfo(path("report - Copy.txt")).isDir());
        QCOMPARE(contents(path("report - Copy (2).txt")), QByteArray("keep 2"));
        QCOMPARE(contents(path("report - Copy (4).txt")), QByteArray("keep 4"));
        QCOMPARE(m_conflicts.shown, 0);
    }

    void concurrentPastes()
    {
        if (!m_experience) QSKIP("Optional paste policy absent");
        QVERIFY(writeFile(path("race.txt")));
        clipboard({path("race.txt")});
        QSignalSpy finished(KIO::FileUndoManager::self(), &KIO::FileUndoManager::jobRecordingFinished);
        QTRY_COMPARE(view()->itemsCount(), 1);
        for (int pair = 0; pair < 10; ++pair) {
            QCOMPARE(view()->url(), QUrl::fromLocalFile(m_directory->path()));
            view()->paste();
            view()->paste();
            QTRY_COMPARE(finished.size(), 2 * (pair + 1));
            for (int index = 1; index <= 2 * (pair + 1); ++index) {
                const QString copy = index == 1 ? QStringLiteral("race - Copy.txt")
                                               : QStringLiteral("race - Copy (%1).txt").arg(index);
                QCOMPARE(contents(m_directory->filePath(copy)), QByteArray("original\n"));
            }
        }
        QCOMPARE(contents(path("race.txt")), QByteArray("original\n"));
        QCOMPARE(m_conflicts.shown, 0);
    }

    void dottedFolderOccupiedByFile()
    {
        if (!m_experience) QSKIP("Optional paste policy absent");
        QVERIFY(QDir().mkdir(path("Project.v1")));
        QVERIFY(writeFile(path("Project.v1/child.txt")));
        QVERIFY(writeFile(path("Project.v1 - Copy"), "keep"));
        clipboard({path("Project.v1")});
        QSignalSpy finished(KIO::FileUndoManager::self(), &KIO::FileUndoManager::jobRecordingFinished);
        view()->paste();
        QTRY_COMPARE(finished.size(), 1);
        QCOMPARE(contents(path("Project.v1 - Copy (2)/child.txt")), QByteArray("original\n"));
        QCOMPARE(contents(path("Project.v1 - Copy")), QByteArray("keep"));
        QCOMPARE(m_conflicts.shown, 0);
    }

    void symbolicLinks()
    {
        if (!m_experience) QSKIP("Optional paste policy absent");
        QVERIFY(writeFile(path("target.txt")));
        QVERIFY(QFile::link(path("target.txt"), path("link.txt")));
        QVERIFY(QFile::link(path("missing.txt"), path("broken.txt")));
        clipboard({path("link.txt"), path("broken.txt")});
        QSignalSpy finished(KIO::FileUndoManager::self(), &KIO::FileUndoManager::jobRecordingFinished);
        view()->paste();
        QTRY_COMPARE(finished.size(), 1);
        QVERIFY(QFileInfo(path("link - Copy.txt")).isSymLink());
        QCOMPARE(QFileInfo(path("link - Copy.txt")).symLinkTarget(), path("target.txt"));
        QVERIFY(QFileInfo(path("broken - Copy.txt")).isSymLink());
        QCOMPARE(QFileInfo(path("broken - Copy.txt")).symLinkTarget(), path("missing.txt"));
        QCOMPARE(contents(path("target.txt")), QByteArray("original\n"));
        QCOMPARE(m_conflicts.shown, 0);
    }

    void directoryAlias()
    {
        if (!m_experience) QSKIP("Optional paste policy absent");
        QTemporaryDir aliases;
        const QString alias = aliases.filePath("alias");
        QVERIFY(QFile::link(m_directory->path(), alias));
        QVERIFY(writeFile(path("alias.txt")));
        clipboard({alias + "/alias.txt"});
        QSignalSpy finished(KIO::FileUndoManager::self(), &KIO::FileUndoManager::jobRecordingFinished);
        view()->paste();
        QTRY_COMPARE(finished.size(), 1);
        QCOMPARE(contents(path("alias - Copy.txt")), QByteArray("original\n"));
        QCOMPARE(m_conflicts.shown, 0);
    }

    void crossDirectoryConflict_data()
    {
        QTest::addColumn<bool>("directory");
        QTest::newRow("file") << false;
        QTest::newRow("folder") << true;
    }

    void crossDirectoryConflict()
    {
        QFETCH(bool, directory);
        QTemporaryDir other;
        const QString source = other.filePath("existing");
        const QString target = path("existing");
        if (directory) {
            QVERIFY(QDir().mkdir(source));
            QVERIFY(QDir().mkdir(target));
        } else {
            QVERIFY(writeFile(source, "source"));
            QVERIFY(writeFile(target, "destination"));
        }
        clipboard({source});
        QSignalSpy finished(KIO::FileUndoManager::self(), &KIO::FileUndoManager::jobRecordingFinished);
        view()->paste();
        QTRY_COMPARE(m_conflicts.shown, 1);
        QTest::qWait(50); // Cancellation does not add an undo command.
        QCOMPARE(finished.size(), 0);
        QVERIFY(!QFile::exists(path("existing - Copy")));
        if (!directory) QCOMPARE(contents(target), QByteArray("destination"));
    }

    void mixedSources()
    {
        if (!m_experience) QSKIP("Optional paste policy absent");
        QTemporaryDir other;
        QVERIFY(writeFile(path("local.txt")));
        QVERIFY(writeFile(path("foreign.txt"), "destination"));
        QVERIFY(writeFile(other.filePath("foreign.txt"), "source"));
        clipboard({path("local.txt"), other.filePath("foreign.txt")});
        m_conflicts.skip = true;
        QSignalSpy finished(KIO::FileUndoManager::self(), &KIO::FileUndoManager::jobRecordingFinished);
        view()->paste();
        QTRY_COMPARE(finished.size(), 1);
        QCOMPARE(contents(path("local - Copy.txt")), QByteArray("original\n"));
        QCOMPARE(contents(path("foreign.txt")), QByteArray("destination"));
        QVERIFY(!QFile::exists(path("foreign - Copy.txt")));
        QCOMPARE(m_conflicts.shown, 1);
    }

    void crossDirectoryCopyAndCut()
    {
        QTemporaryDir other;
        QVERIFY(writeFile(other.filePath("copy.txt")));
        clipboard({other.filePath("copy.txt")});
        QSignalSpy finished(KIO::FileUndoManager::self(), &KIO::FileUndoManager::jobRecordingFinished);
        view()->paste();
        QTRY_COMPARE(finished.size(), 1);
        QCOMPARE(contents(path("copy.txt")), QByteArray("original\n"));
        QVERIFY(QFile::exists(other.filePath("copy.txt")));
        QVERIFY(writeFile(other.filePath("cut.txt")));
        clipboard({other.filePath("cut.txt")}, true);
        view()->paste();
        QTRY_COMPARE(finished.size(), 2);
        QCOMPARE(contents(path("cut.txt")), QByteArray("original\n"));
        QVERIFY(!QFile::exists(other.filePath("cut.txt")));
        QCOMPARE(m_conflicts.shown, 0);
    }

    void cutInSameDirectory()
    {
        QVERIFY(writeFile(path("stay.txt")));
        clipboard({path("stay.txt")}, true);
        QSignalSpy started(KIO::FileUndoManager::self(), &KIO::FileUndoManager::jobRecordingStarted);
        view()->paste();
        QTRY_COMPARE(started.size(), 1);
        QTest::qWait(200); // Native same-directory move is a no-op, with no undo record.
        QCOMPARE(contents(path("stay.txt")), QByteArray("original\n"));
        QVERIFY(!QFile::exists(path("stay - Copy.txt")));
    }

    void rawClipboardData()
    {
        QApplication::clipboard()->setText(QStringLiteral("plain clipboard content"));
        view()->paste();
        QTRY_COMPARE(m_conflicts.rawDataShown, 1);
        QTRY_COMPARE(view()->itemsCount(), 0);
        QCOMPARE(m_conflicts.shown, 0);
    }

private:
    WinixExplorerView *view() { return m_window->activeViewContainer()->view(); }
    QString path(const char *name) { return m_directory->filePath(QString::fromUtf8(name)); }
    void clipboard(const QStringList &paths, bool cut = false)
    {
        auto *mime = new QMimeData;
        QList<QUrl> urls;
        for (const auto &path : paths) urls << QUrl::fromLocalFile(path);
        mime->setUrls(urls);
        KIO::setClipboardDataCut(mime, cut);
        QApplication::clipboard()->setMimeData(mime);
    }
    bool m_experience = false;
    ConflictWatch m_conflicts;
    std::unique_ptr<QTemporaryDir> m_directory;
    std::unique_ptr<WinixExplorerMainWindow> m_window;
};

QTEST_MAIN(SameFolderPasteTest)
#include "samefolderpastetest.moc"
