// SPDX-License-Identifier: GPL-2.0-or-later

#include "winixexplorermainwindow.h"
#include "winixexplorerviewcontainer.h"
#include "plugins/explorerexperiencehost.h"
#include "selectionmode/topbar.h"
#include "selectionmode/actiontexthelper.h"
#include "views/winixexplorerview.h"

#include <KActionCollection>
#include <KStandardAction>

#include <QApplication>
#include <QClipboard>
#include <QFile>
#include <QMimeData>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

class SelectionModePolicyTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();
    void cleanup();
    void noSelectionActions();
    void centralEntryPoints();
    void shortcutsWithoutSelection();
    void selectedFileOperations();
    void deletedActionTextIsDiscarded();

private:
    bool m_allowed = true;
    QTemporaryDir m_directory;
    std::unique_ptr<WinixExplorerMainWindow> m_window;
};

void SelectionModePolicyTest::deletedActionTextIsDiscarded()
{
    SelectionMode::ActionTextHelper helper(nullptr);
    QAction survivor(QStringLiteral("Copy"));
    helper.registerTextWhenNothingIsSelected(&survivor, QStringLiteral("Copy…"));
    auto removed = std::make_unique<QAction>(QStringLiteral("Cut"));
    helper.registerTextWhenNothingIsSelected(removed.get(), QStringLiteral("Cut…"));
    removed.reset();
    helper.textsWhenNothingIsSelectedEnabled(true);
    QCOMPARE(survivor.text(), QStringLiteral("Copy…"));
    helper.textsWhenNothingIsSelectedEnabled(false);
    QCOMPARE(survivor.text(), QStringLiteral("Copy"));

    SelectionMode::ActionTextHelper empty(nullptr);
    removed = std::make_unique<QAction>(QStringLiteral("Cut"));
    empty.registerTextWhenNothingIsSelected(removed.get(), QStringLiteral("Cut…"));
    removed.reset();
    empty.textsWhenNothingIsSelectedEnabled(true);
    empty.textsWhenNothingIsSelectedEnabled(false);
}

void SelectionModePolicyTest::initTestCase()
{
    QStandardPaths::setTestModeEnabled(!qEnvironmentVariableIsSet("WINIX_EXPERIENCE_TEST_PROFILE"));
    m_allowed = !qEnvironmentVariableIsSet("WINIX_EXPECT_SELECTION_MODE") || qEnvironmentVariableIntValue("WINIX_EXPECT_SELECTION_MODE") != 0;
    QCOMPARE(WinixExplorer::ExplorerExperience::allowsSelectionMode(), m_allowed);
    QVERIFY(m_directory.isValid());
    QFile file(m_directory.filePath(QStringLiteral("example.txt")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write("example\n"), 8);
}

void SelectionModePolicyTest::init()
{
    m_window = std::make_unique<WinixExplorerMainWindow>();
    m_window->openDirectories({QUrl::fromLocalFile(m_directory.path())}, false);
    m_window->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
    QTRY_COMPARE(m_window->activeViewContainer()->view()->itemsCount(), 1);
    m_window->activeViewContainer()->view()->clearSelection();
}

void SelectionModePolicyTest::cleanup()
{
    m_window.reset();
    QApplication::clipboard()->clear();
}

void SelectionModePolicyTest::noSelectionActions()
{
    auto *actions = m_window->actionCollection();
    for (const auto *name : {"edit_copy", "edit_cut", "renamefile", "movetotrash", "deletefile", "duplicate", "copy_location"}) {
        auto *action = actions->action(QString::fromLatin1(name));
        QVERIFY2(action, name);
        QCOMPARE(action->isEnabled(), m_allowed);
    }
    for (const auto *name : {"toggle_selection_mode", "toggle_selection_mode_tool_bar"}) {
        auto *action = actions->action(QString::fromLatin1(name));
        QCOMPARE(action->isVisible(), m_allowed);
        QCOMPARE(action->isEnabled(), m_allowed);
        QVERIFY(!action->isChecked());
    }
    // These commands also work on the current directory without a selection.
    QVERIFY(actions->action(QStringLiteral("properties"))->isEnabled());
    QVERIFY(actions->action(QStringLiteral("add_to_places"))->isEnabled());
}

void SelectionModePolicyTest::centralEntryPoints()
{
    auto *container = m_window->activeViewContainer();
    QSignalSpy changed(container, &WinixExplorerViewContainer::selectionModeChanged);
    for (auto contents : {SelectionMode::BottomBar::CopyContents, SelectionMode::BottomBar::CopyLocationContents,
                          SelectionMode::BottomBar::CopyToOtherViewContents, SelectionMode::BottomBar::CutContents,
                          SelectionMode::BottomBar::DeleteContents, SelectionMode::BottomBar::DuplicateContents,
                          SelectionMode::BottomBar::GeneralContents, SelectionMode::BottomBar::MoveToOtherViewContents,
                          SelectionMode::BottomBar::MoveToTrashContents, SelectionMode::BottomBar::RenameContents}) {
        container->setSelectionModeEnabled(true, m_window->actionCollection(), contents);
        QCOMPARE(container->isSelectionModeEnabled(), m_allowed);
        QCOMPARE(container->view()->selectionMode(), m_allowed);
        container->setSelectionModeEnabled(false);
    }
    if (!m_allowed) {
        QCOMPARE(changed.count(), 0);
        QVERIFY(container->findChildren<SelectionMode::TopBar *>().isEmpty());
        QVERIFY(container->findChildren<SelectionMode::BottomBar *>().isEmpty());
    }
    // This is also the signal used by the file-view controller for touch requests.
    QVERIFY(QMetaObject::invokeMethod(container->view(), "selectionModeChangeRequested", Q_ARG(bool, true)));
    QCOMPARE(container->isSelectionModeEnabled(), m_allowed);
    container->setSelectionModeEnabled(false);
    // A direct request must not leave the toggle checked when entry was refused.
    QVERIFY(QMetaObject::invokeMethod(m_window.get(), "toggleSelectionMode"));
    QCOMPARE(container->isSelectionModeEnabled(), m_allowed);
    QCOMPARE(m_window->actionCollection()->action(QStringLiteral("toggle_selection_mode"))->isChecked(), m_allowed);
}

void SelectionModePolicyTest::shortcutsWithoutSelection()
{
    auto *container = m_window->activeViewContainer();
    auto *view = container->view();
    m_window->QWidget::activateWindow();
    view->setFocus();
    QTRY_VERIFY(view->hasFocus());
    for (const auto &keys : {QKeySequence(Qt::CTRL | Qt::Key_C), QKeySequence(Qt::CTRL | Qt::Key_X), QKeySequence(Qt::Key_F2),
                             QKeySequence(Qt::Key_Delete), QKeySequence(Qt::SHIFT | Qt::Key_Delete),
                             QKeySequence(Qt::CTRL | Qt::Key_D), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_C), QKeySequence(Qt::Key_Space)}) {
        view->clearSelection();
        QTest::keySequence(view, keys);
        QTest::qWait(30);
        QCOMPARE(container->isSelectionModeEnabled(), m_allowed);
        container->setSelectionModeEnabled(false);
    }
}

void SelectionModePolicyTest::selectedFileOperations()
{
    auto *container = m_window->activeViewContainer();
    auto *view = container->view();
    auto *actions = m_window->actionCollection();
    view->selectAll();
    QTRY_COMPARE(view->selectedItemsCount(), 1);
    for (const auto *name : {"edit_copy", "edit_cut", "renamefile", "movetotrash", "deletefile", "duplicate", "copy_location"}) {
        QTRY_VERIFY2(actions->action(QString::fromLatin1(name))->isEnabled(), name);
    }
    const auto expected = QList<QUrl>{QUrl::fromLocalFile(m_directory.filePath(QStringLiteral("example.txt")))};
    actions->action(QStringLiteral("edit_copy"))->trigger();
    QTRY_COMPARE(QApplication::clipboard()->mimeData()->urls(), expected);
    QVERIFY(!container->isSelectionModeEnabled());
    actions->action(QStringLiteral("edit_cut"))->trigger();
    QTRY_COMPARE(QApplication::clipboard()->mimeData()->urls(), expected);
    QCOMPARE(QApplication::clipboard()->mimeData()->data(QStringLiteral("application/x-kde-cutselection")), QByteArray("1"));
    QVERIFY(!container->isSelectionModeEnabled());
    view->clearSelection();
    QTRY_COMPARE(actions->action(QStringLiteral("edit_copy"))->isEnabled(), m_allowed);
    QTRY_COMPARE(actions->action(QStringLiteral("renamefile"))->isEnabled(), m_allowed);
}

QTEST_MAIN(SelectionModePolicyTest)
#include "selectionmodepolicytest.moc"
