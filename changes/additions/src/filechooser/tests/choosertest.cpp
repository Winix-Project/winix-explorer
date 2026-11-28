// SPDX-License-Identifier: GPL-2.0-or-later
#include "dialog.h"
#include "portal.h"
#include "views/winixexplorerview.h"
#include "winixexplorerviewcontainer.h"
#include "plugins/applicationui.h"
#include <KActionCollection>
#include <KLocalizedString>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QFile>
#include <QLineEdit>
#include <QMessageBox>
#include <QImage>
#include <QDockWidget>
#include <QTabBar>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

using namespace WinixChooser;
class ChooserTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_files;
    QString file(const QString &name) { return m_files.filePath(name); }
    QVariantMap options() { return {{QStringLiteral("current_folder"), QFile::encodeName(m_files.path())}}; }
    void name(Dialog &dialog, const QString &text) { dialog.findChild<QLineEdit *>(QStringLiteral("chooserFileName"))->setText(text); }
private Q_SLOTS:
    void initTestCase()
    {
        QApplication::setQuitOnLastWindowClosed(false);
        QCoreApplication::setQuitLockEnabled(false);
        KLocalizedString::setApplicationDomain("winixexplorer");
        WinixExplorer::initializeApplicationUi(*qApp);
        registerTypes(); QVERIFY(m_files.isValid());
        for (const auto &entry : {QStringLiteral("sample.txt"), QStringLiteral("مسافة name.txt"), QStringLiteral("picture.png")}) {
            QFile output(file(entry)); QVERIFY(output.open(QIODevice::WriteOnly)); output.write("fixture\n");
        }
        QImage image(2, 2, QImage::Format_RGB32); image.fill(Qt::red); QVERIFY(image.save(file(QStringLiteral("picture.png"))));
        QVERIFY(QDir(m_files.path()).mkdir(QStringLiteral("folder")));
    }
    void sharedMainWindowUi()
    {
        Dialog dialog(Dialog::Open, QStringLiteral("Choose a fixture"), options());
        QVERIFY(qobject_cast<WinixExplorerMainWindow *>(&dialog));
        QVERIFY(!dialog.autoSaveSettings());
        if (qEnvironmentVariableIsEmpty("WINIX_CHOOSER_REQUIRE_UI")) QSKIP("Pass the Winix plugin roots to exercise the complete installed interface.");
        QVERIFY2(dialog.hasRibbon(), "The chooser must load the existing Ribbon plugin.");
        auto *tabs = dialog.findChild<QTabBar *>(QStringLiteral("ribbonTabs"));
        QVERIFY(tabs); QVERIFY(tabs->count() >= 4);
        auto *search = dialog.findChild<QLineEdit *>(QStringLiteral("ribbonSearchBox"));
        QVERIFY(search);
        auto *preview = dialog.findChild<QDockWidget *>(QStringLiteral("winixPreviewDock"));
        QVERIFY(preview); QVERIFY(preview->widget());
        QVERIFY(preview->widget()->metaObject()->indexOfSignal("previewReady(QJsonObject)") >= 0);
        QVERIFY(dialog.actionCollection()->action(QStringLiteral("show_information_panel")));
        dialog.show(); QTest::qWait(150);
        dialog.actionCollection()->action(QStringLiteral("show_winixpreview_panel"))->trigger();
        QTRY_VERIFY(preview->isVisible());
        QSignalSpy ready(preview->widget(), SIGNAL(previewReady(QJsonObject)));
        QSignalSpy failed(preview->widget(), SIGNAL(previewFailed(QString)));
        QTRY_COMPARE(dialog.activeViewContainer()->view()->itemsCount(), 4);
        dialog.activeViewContainer()->view()->selectItems(QRegularExpression(QStringLiteral("^sample\\.txt$")), true);
        QTRY_COMPARE(dialog.activeViewContainer()->view()->selectedItemsCount(), 1);
        if (!qEnvironmentVariableIsEmpty("WINIX_CHOOSER_LIVE_PREVIEW")) {
            QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty() || !failed.isEmpty(), 20000);
            QVERIFY2(!ready.isEmpty(), failed.isEmpty() ? "No rendered preview" : qPrintable(failed.first().first().toString()));
        }
        QVERIFY(dialog.grab().save(QStringLiteral("chooser-mainwindow.png")));
        // Compare against the real manager on the same fixtures, not a separately drawn reference.
        WinixExplorerMainWindow manager;
        manager.resetAutoSaveSettings();
        manager.openDirectories({QUrl::fromLocalFile(m_files.path())}, false);
        manager.resize(dialog.size()); manager.show(); QTest::qWait(150);
        QVERIFY(manager.hasRibbon());
        auto *managerTabs = manager.findChild<QTabBar *>(QStringLiteral("ribbonTabs"));
        QVERIFY(managerTabs); QCOMPARE(tabs->count(), managerTabs->count());
        for (int i = 0; i < tabs->count(); ++i) QCOMPARE(tabs->tabText(i).remove(QLatin1Char('&')), managerTabs->tabText(i).remove(QLatin1Char('&')));
        QCOMPARE(QByteArray(preview->widget()->metaObject()->className()), QByteArray(manager.findChild<QDockWidget *>(QStringLiteral("winixPreviewDock"))->widget()->metaObject()->className()));
        QVERIFY(manager.grab().save(QStringLiteral("manager-mainwindow.png")));
        // Submit through the actual Ribbon search field and select its real result.
        auto *view = dialog.activeViewContainer()->view();
        QSignalSpy listed(view, &WinixExplorerView::directoryLoadingCompleted);
        search->setText(QStringLiteral("sample"));
        QVERIFY(QMetaObject::invokeMethod(search, "returnPressed", Qt::DirectConnection));
        QTRY_VERIFY(dialog.activeViewContainer()->isSearchModeEnabled());
        QTRY_VERIFY_WITH_TIMEOUT(!listed.isEmpty(), 20000);
        QTRY_COMPARE_WITH_TIMEOUT(view->itemsCount(), 1, 20000);
        view->selectItems(QRegularExpression(QStringLiteral("^sample\\.txt$")), true);
        QTRY_COMPARE(view->selectedItemsCount(), 1);
        QTRY_COMPARE(dialog.findChild<QLineEdit *>(QStringLiteral("chooserFileName"))->text(), file(QStringLiteral("sample.txt")));
        QSignalSpy finished(&dialog, &Dialog::finished);
        // Activation of a search result must return the file to the caller.
        Q_EMIT view->itemActivated(KFileItem(QUrl::fromLocalFile(file(QStringLiteral("sample.txt")))));
        QCOMPARE(finished.size(), 1);
        QCOMPARE(dialog.result(), int(QDialog::Accepted));
        QCOMPARE(QUrl(dialog.results().value(QStringLiteral("uris")).toStringList().first()).toLocalFile(), file(QStringLiteral("sample.txt")));
    }
    void tabSwitchAndCancellation()
    {
        Dialog dialog(Dialog::Open, {}, options());
        dialog.openNewTabAndActivate(QUrl::fromLocalFile(file(QStringLiteral("folder"))));
        QCOMPARE(dialog.activeViewContainer()->view()->url().toLocalFile(), file(QStringLiteral("folder")));
        dialog.navigate(QUrl::fromLocalFile(m_files.path()));
        QSignalSpy finished(&dialog, &Dialog::finished);
        dialog.close(); dialog.reject();
        QCOMPARE(finished.size(), 1); QCOMPARE(dialog.result(), int(QDialog::Rejected));
        QVERIFY(dialog.results().isEmpty());
    }
    void activationSelectsInsteadOfLaunching()
    {
        for (const auto &entry : {QStringLiteral("archive.zip"), QStringLiteral("program.sh"), QStringLiteral("link.desktop")}) {
            QFile fixture(file(entry)); QVERIFY(fixture.open(QIODevice::WriteOnly)); fixture.close();
            Dialog dialog(Dialog::Open, {}, options());
            auto *view = dialog.activeViewContainer()->view();
            Q_EMIT view->itemActivated(KFileItem(QUrl::fromLocalFile(file(entry))));
            QCOMPARE(dialog.result(), int(QDialog::Accepted));
            QCOMPARE(QUrl(dialog.results().value(QStringLiteral("uris")).toStringList().first()).toLocalFile(), file(entry));
            QVERIFY(QFile::remove(file(entry)));
        }
    }
    void openAndUnicode()
    {
        for (const auto &entry : {QStringLiteral("sample.txt"), QStringLiteral("مسافة name.txt")}) {
            Dialog dialog(Dialog::Open, QStringLiteral("Open"), options()); name(dialog, entry); dialog.accept();
            QCOMPARE(dialog.result(), int(QDialog::Accepted));
            QCOMPARE(QUrl(dialog.results().value(QStringLiteral("uris")).toStringList().first()).toLocalFile(), file(entry));
        }
    }
    void rejectMissingAndWrongType()
    {
        Dialog dialog(Dialog::Open, {}, options());
        name(dialog, QStringLiteral("missing.txt")); dialog.accept(); QVERIFY(dialog.results().isEmpty());
        name(dialog, QStringLiteral("folder")); dialog.accept(); QVERIFY(dialog.results().isEmpty());
        QCOMPARE(dialog.findChild<WinixExplorerView *>(QStringLiteral("chooserView"))->url().toLocalFile(), file(QStringLiteral("folder")));
        QVERIFY(!dialog.navigate(QUrl(QStringLiteral("https://example.invalid/"))));
    }
    void folders()
    {
        auto values = options(); values.insert(QStringLiteral("directory"), true);
        Dialog dialog(Dialog::Open, {}, values); dialog.accept();
        QCOMPARE(dialog.result(), int(QDialog::Accepted));
        QCOMPARE(QUrl(dialog.results().value(QStringLiteral("uris")).toStringList().first()).toLocalFile(), m_files.path());
        Dialog wrong(Dialog::Open, {}, values); name(wrong, QStringLiteral("sample.txt")); wrong.accept(); QVERIFY(wrong.results().isEmpty());
    }
    void multipleFiles()
    {
        auto values = options(); values.insert(QStringLiteral("multiple"), true);
        Dialog dialog(Dialog::Open, {}, values);
        auto *view = dialog.findChild<WinixExplorerView *>(QStringLiteral("chooserView"));
        view->markUrlsAsSelected({QUrl::fromLocalFile(file(QStringLiteral("sample.txt"))), QUrl::fromLocalFile(file(QStringLiteral("picture.png")))});
        QTRY_COMPARE(view->selectedItemsCount(), 2);
        dialog.accept();
        QCOMPARE(dialog.results().value(QStringLiteral("uris")).toStringList().size(), 2);
    }
    void saveDoesNotWrite()
    {
        Dialog dialog(Dialog::Save, {}, options()); name(dialog, QStringLiteral("new.txt")); dialog.accept();
        QCOMPARE(dialog.result(), int(QDialog::Accepted)); QVERIFY(!QFile::exists(file(QStringLiteral("new.txt"))));
        Dialog missing(Dialog::Save, {}, options()); name(missing, QStringLiteral("missing/new.txt")); missing.accept(); QVERIFY(missing.results().isEmpty());
    }
    void overwriteRequiresConfirmation()
    {
        Dialog dialog(Dialog::Save, {}, options()); name(dialog, QStringLiteral("sample.txt"));
        QTimer::singleShot(0, &dialog, [] { auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()); QVERIFY(box); box->button(QMessageBox::No)->click(); });
        dialog.accept(); QVERIFY(dialog.results().isEmpty());
        QTimer::singleShot(0, &dialog, [] { auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()); QVERIFY(box); box->button(QMessageBox::Yes)->click(); });
        dialog.accept(); QCOMPARE(dialog.result(), int(QDialog::Accepted));
        QFile original(file(QStringLiteral("sample.txt"))); QVERIFY(original.open(QIODevice::ReadOnly)); QCOMPARE(original.readAll(), QByteArray("fixture\n"));
    }
    void suggestedExtension()
    {
        auto values = options(); values.insert(QStringLiteral("filters"), QVariant::fromValue(Filters{{QStringLiteral("Text"), {{0, QStringLiteral("*.txt")}}}}));
        Dialog dialog(Dialog::Save, {}, values); name(dialog, QStringLiteral("report")); dialog.accept();
        QCOMPARE(QUrl(dialog.results().value(QStringLiteral("uris")).toStringList().first()).fileName(), QStringLiteral("report.txt"));
    }
    void filtersAndChoices()
    {
        auto values = options();
        values.insert(QStringLiteral("filters"), QVariant::fromValue(Filters{{QStringLiteral("Text"), {{0, QStringLiteral("*.txt")}}}, {QStringLiteral("Pictures"), {{1, QStringLiteral("image/png")}}}}));
        values.insert(QStringLiteral("choices"), QVariant::fromValue(Choices{{QStringLiteral("encoding"), QStringLiteral("Encoding"), {{QStringLiteral("utf8"), QStringLiteral("UTF-8")}}, QStringLiteral("utf8")}, {QStringLiteral("check"), QStringLiteral("Check"), {}, QStringLiteral("true")}}));
        Dialog dialog(Dialog::Open, {}, values); name(dialog, QStringLiteral("sample.txt")); dialog.accept();
        QCOMPARE(qvariant_cast<Filter>(dialog.results().value(QStringLiteral("current_filter"))).name, QStringLiteral("Text"));
        const auto choices = qvariant_cast<SelectedChoices>(dialog.results().value(QStringLiteral("choices")));
        QCOMPARE(choices.size(), 2); QCOMPARE(choices.at(0).label, QStringLiteral("utf8")); QCOMPARE(choices.at(1).label, QStringLiteral("true"));
        dialog.resize(1040, 700); dialog.show(); QTest::qWait(100); dialog.grab().save(QStringLiteral("chooser-dialog.png"));
    }
    void filterUnionsAndMimeWildcards()
    {
        auto values = options();
        values.insert(QStringLiteral("filters"), QVariant::fromValue(Filters{{QStringLiteral("Many patterns"), {{0, QStringLiteral("*.txt")}, {0, QStringLiteral("*.png")}}}, {QStringLiteral("Images"), {{1, QStringLiteral("image/*")}}}, {QStringLiteral("Mixed"), {{0, QStringLiteral("*.txt")}, {1, QStringLiteral("image/png")}}}}));
        Dialog dialog(Dialog::Open, {}, values);
        auto *view = dialog.findChild<WinixExplorerView *>(QStringLiteral("chooserView"));
        auto *filter = dialog.findChild<QComboBox *>(QStringLiteral("chooserFileType"));
        QTRY_COMPARE(view->itemsCount(), 4);
        filter->setCurrentIndex(1); QTRY_COMPARE(view->itemsCount(), 2);
        filter->setCurrentIndex(2); QTRY_COMPARE(view->itemsCount(), 4);
    }
    void saveManyAvoidsCollisions()
    {
        auto values = options(); values.insert(QStringLiteral("files"), QVariant::fromValue(QList<QByteArray>{"sample.txt", "sample.txt", "new.txt"}));
        Dialog dialog(Dialog::SaveMany, {}, values); dialog.accept();
        const auto uris = dialog.results().value(QStringLiteral("uris")).toStringList(); QCOMPARE(uris.size(), 3);
        QCOMPARE(QUrl(uris[0]).fileName(), QStringLiteral("sample (1).txt")); QCOMPARE(QUrl(uris[1]).fileName(), QStringLiteral("sample (2).txt"));
        values.insert(QStringLiteral("files"), QVariant::fromValue(QList<QByteArray>{"../escape.txt"}));
        Dialog invalid(Dialog::SaveMany, {}, values); invalid.accept(); QVERIFY(invalid.results().isEmpty());
    }
    void portalLifecycleAndCallerValidation()
    {
        auto bus = QDBusConnection::sessionBus(); QVERIFY(bus.isConnected());
        QVERIFY(bus.registerService(QStringLiteral("org.freedesktop.portal.Desktop")));
        auto server = QDBusConnection::connectToBus(qgetenv("DBUS_SESSION_BUS_ADDRESS"), QStringLiteral("chooser-test-server"));
        QVERIFY(server.registerService(QStringLiteral("org.winix.ChooserTest")));
        Portal portal(server);
        QVERIFY(server.registerObject(QStringLiteral("/org/freedesktop/portal/desktop"), &portal, QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllProperties));
        const auto path = QStringLiteral("/org/freedesktop/portal/desktop/request/test/one");
        auto call = QDBusMessage::createMethodCall(QStringLiteral("org.winix.ChooserTest"), QStringLiteral("/org/freedesktop/portal/desktop"), QStringLiteral("org.freedesktop.impl.portal.FileChooser"), QStringLiteral("OpenFile"));
        call.setArguments({QVariant::fromValue(QDBusObjectPath(path)), QStringLiteral("test"), QString(), QStringLiteral("Open"), options()});
        auto pending = bus.asyncCall(call);
        QTRY_COMPARE_WITH_TIMEOUT(portal.dialogs().size(), 1, 3000);
        name(*portal.dialogs().first(), QStringLiteral("sample.txt")); portal.dialogs().first()->accept();
        QDBusPendingCallWatcher watcher(pending);
        QTRY_VERIFY(watcher.isFinished());
        QDBusPendingReply<uint, QVariantMap> reply = watcher; QVERIFY2(!reply.isError(), qPrintable(reply.error().message())); QCOMPARE(reply.argumentAt<0>(), uint(0));
        const auto other = QDBusConnection::connectToBus(qgetenv("DBUS_SESSION_BUS_ADDRESS"), QStringLiteral("untrusted-test-client"));
        QDBusPendingCallWatcher untrusted(other.asyncCall(call)); QTRY_VERIFY(untrusted.isFinished());
        QDBusPendingReply<uint, QVariantMap> denied = untrusted; QCOMPARE(denied.argumentAt<0>(), uint(2)); QVERIFY(portal.dialogs().isEmpty());
        QDBusPendingCallWatcher cancel(bus.asyncCall(call)); QTRY_COMPARE(portal.dialogs().size(), 1);
        auto close = QDBusMessage::createMethodCall(QStringLiteral("org.winix.ChooserTest"), path, QStringLiteral("org.freedesktop.impl.portal.Request"), QStringLiteral("Close"));
        bus.asyncCall(close); QTRY_VERIFY(cancel.isFinished());
        QDBusPendingReply<uint, QVariantMap> cancelled = cancel; QCOMPARE(cancelled.argumentAt<0>(), uint(1)); QVERIFY(cancelled.argumentAt<1>().isEmpty());
        server.unregisterObject(QStringLiteral("/org/freedesktop/portal/desktop"));
        bus.unregisterService(QStringLiteral("org.freedesktop.portal.Desktop")); server.unregisterService(QStringLiteral("org.winix.ChooserTest"));
        QDBusConnection::disconnectFromBus(QStringLiteral("untrusted-test-client"));
        QDBusConnection::disconnectFromBus(QStringLiteral("chooser-test-server"));
    }
};
QTEST_MAIN(ChooserTest)
#include "choosertest.moc"
