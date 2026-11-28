// SPDX-License-Identifier: GPL-2.0-or-later
#include "portal.h"
#include "plugins/applicationui.h"
#include <KLocalizedString>
#include <QApplication>
#include <QFile>
#include <QDir>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusConnectionInterface>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QProcess>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>
#include <signal.h>

using namespace WinixChooser;
class NativeIntegrationTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_files;
    QProcess m_frontend;
    Portal *m_portal = nullptr;
    uint m_externalPid = 0;
    bool m_received = false;
    uint m_response = 2;
    QVariantMap m_responseResults;
public Q_SLOTS:
    void receiveResult(uint response, const QVariantMap &results) { m_received = true; m_response = response; m_responseResults = results; }
private Q_SLOTS:
    void initTestCase()
    {
        QApplication::setQuitOnLastWindowClosed(false);
        QCoreApplication::setQuitLockEnabled(false);
        KLocalizedString::setApplicationDomain("winixexplorer");
        WinixExplorer::initializeApplicationUi(*qApp);
        auto bus = QDBusConnection::sessionBus();
        m_portal = new Portal(bus, this);
        QVERIFY(bus.registerObject(QStringLiteral("/org/freedesktop/portal/desktop"), m_portal, QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllProperties));
        QVERIFY(bus.registerService(QStringLiteral("org.freedesktop.impl.portal.desktop.winix")));
        QFile sample(m_files.filePath(QStringLiteral("sample.txt"))); QVERIFY(sample.open(QIODevice::WriteOnly)); sample.write("fixture\n"); sample.close();
        QFile iso(m_files.filePath(QStringLiteral("sample.iso"))); QVERIFY(iso.open(QIODevice::WriteOnly)); iso.write("chooser fixture, not boot media\n"); iso.close();
        m_frontend.setProcessChannelMode(QProcess::MergedChannels);
        m_frontend.setStandardOutputFile(QStringLiteral("native-portal.log"));
        m_frontend.start(QStringLiteral("/usr/libexec/xdg-desktop-portal"), {QStringLiteral("--verbose")});
        QVERIFY(m_frontend.waitForStarted());
        QTest::qWait(1500);
        QVERIFY2(m_frontend.state() == QProcess::Running, "The portal broker exited; see native-portal.log");
        auto query = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.portal.Desktop"), QStringLiteral("/org/freedesktop/portal/desktop"), QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("Get"));
        query.setArguments({QStringLiteral("org.freedesktop.portal.FileChooser"), QStringLiteral("version")});
        QDBusPendingCallWatcher ready(bus.asyncCall(query)); QTRY_VERIFY_WITH_TIMEOUT(ready.isFinished(), 3000);
        QDBusPendingReply<QVariant> version = ready;
        QVERIFY2(!version.isError(), qPrintable(version.error().message() + QStringLiteral("; see native-portal.log")));
    }
    void nativeDialogs_data()
    {
        QTest::addColumn<QString>("toolkit"); QTest::addColumn<QString>("operation");
        for (const auto &toolkit : {QStringLiteral("Qt"), QStringLiteral("GTK")}) {
            for (const auto &operation : {QStringLiteral("open"), QStringLiteral("save"), QStringLiteral("directory"), QStringLiteral("cancel")}) {
                QTest::newRow(qPrintable(toolkit + QLatin1Char('-') + operation)) << toolkit << operation;
            }
        }
        if (!qEnvironmentVariableIsEmpty("WINIX_CHOOSER_TEST_BROWSER")) {
            for (const auto &operation : {QStringLiteral("open"), QStringLiteral("save"), QStringLiteral("cancel")})
                QTest::newRow(qPrintable(QStringLiteral("Browser-") + operation)) << QStringLiteral("Browser") << operation;
        }
        if (!qEnvironmentVariableIsEmpty("WINIX_CHOOSER_TEST_VIRT_MANAGER")) {
            for (const auto &operation : {QStringLiteral("open"), QStringLiteral("directory"), QStringLiteral("cancel")})
                QTest::newRow(qPrintable(QStringLiteral("VirtManager-") + operation)) << QStringLiteral("VirtManager") << operation;
        }
    }
    void nativeDialogs()
    {
        QFETCH(QString, toolkit); QFETCH(QString, operation);
        QProcess client;
        auto environment = QProcessEnvironment::systemEnvironment();
        environment.insert(QStringLiteral("GTK_USE_PORTAL"), QStringLiteral("1"));
        environment.insert(QStringLiteral("QT_QPA_PLATFORMTHEME"), QStringLiteral("xdgdesktopportal"));
        client.setProcessEnvironment(environment);
        if (toolkit == QLatin1String("Qt")) client.start(QCoreApplication::applicationDirPath() + QStringLiteral("/winixchoosernativeclient"), {operation, m_files.path()});
        else if (toolkit == QLatin1String("GTK")) client.start(QStringLiteral("/usr/bin/python3"), {QStringLiteral(WINIXCHOOSER_GTK_CLIENT), operation, m_files.path()});
        else if (toolkit == QLatin1String("VirtManager")) client.start(QStringLiteral("/usr/bin/python3"), {QStringLiteral(WINIXCHOOSER_VIRT_MANAGER_CLIENT), operation, m_files.path()});
        else client.start(QStringLiteral("/usr/bin/python3"), {QStringLiteral(WINIXCHOOSER_BROWSER_CLIENT), operation, m_files.path()});
        QVERIFY(client.waitForStarted());
        QTRY_VERIFY_WITH_TIMEOUT(m_portal->dialogs().size() == 1 || client.state() == QProcess::NotRunning, 20000);
        QVERIFY2(m_portal->dialogs().size() == 1, client.readAllStandardError().constData());
        auto *dialog = m_portal->dialogs().first();
        const QString selectedFile = toolkit == QLatin1String("VirtManager") ? QStringLiteral("sample.iso") : QStringLiteral("sample.txt");
        if (!qEnvironmentVariableIsEmpty("WINIX_CHOOSER_REQUIRE_UI")) {
            QVERIFY(dialog->hasRibbon());
            QVERIFY(dialog->findChild<QLineEdit *>(QStringLiteral("ribbonSearchBox")));
            QVERIFY(dialog->findChild<QWidget *>(QStringLiteral("winixPreviewDock")));
            if (toolkit == QLatin1String("Browser") && operation == QLatin1String("open"))
                QVERIFY(dialog->grab().save(QStringLiteral("browser-upload-mainwindow.png")));
            if (toolkit == QLatin1String("VirtManager") && operation == QLatin1String("open")) {
                QTest::qWait(250); // Let the shared Ribbon and directory listing finish their queued layout work.
                QVERIFY(dialog->grab().save(QStringLiteral("virt-manager-mainwindow.png")));
            }
        }
        if (operation == QLatin1String("cancel")) dialog->reject();
        else {
            auto *name = dialog->findChild<QLineEdit *>(QStringLiteral("chooserFileName"));
            name->setText(operation == QLatin1String("directory") ? m_files.path() : m_files.filePath(operation == QLatin1String("save") ? QStringLiteral("new.txt") : selectedFile));
            dialog->accept();
        }
        QTRY_VERIFY_WITH_TIMEOUT(client.state() == QProcess::NotRunning, 10000);
        const auto output = client.readAllStandardOutput();
        QVERIFY2(client.exitCode() == 0, client.readAllStandardError().constData());
        const auto result = QJsonDocument::fromJson(output).object();
        QVERIFY2(result.contains(QStringLiteral("selected")), output.constData());
        const QString expected = operation == QLatin1String("cancel") ? QString() : operation == QLatin1String("directory") ? m_files.path() : m_files.filePath(operation == QLatin1String("save") ? QStringLiteral("new.txt") : selectedFile);
        QCOMPARE(result.value(QStringLiteral("selected")).toString(), expected);
        if (toolkit == QLatin1String("Browser") && operation == QLatin1String("save")) {
            QVERIFY(QFile::exists(m_files.filePath(QStringLiteral("new.txt"))));
            QVERIFY(QFile::remove(m_files.filePath(QStringLiteral("new.txt"))));
        } else QVERIFY(!QFile::exists(m_files.filePath(QStringLiteral("new.txt"))));
    }
    void bulkSaveProtocol()
    {
        auto bus = QDBusConnection::sessionBus();
        QString sender = bus.baseService().mid(1); sender.replace(QLatin1Char('.'), QLatin1Char('_'));
        const QString path = QStringLiteral("/org/freedesktop/portal/desktop/request/") + sender + QStringLiteral("/bulk_save");
        QVERIFY(bus.connect(QStringLiteral("org.freedesktop.portal.Desktop"), path, QStringLiteral("org.freedesktop.portal.Request"), QStringLiteral("Response"), this, SLOT(receiveResult(uint,QVariantMap))));
        QVariantMap options{{QStringLiteral("handle_token"), QStringLiteral("bulk_save")}, {QStringLiteral("current_folder"), QFile::encodeName(m_files.path())}, {QStringLiteral("files"), QVariant::fromValue(QList<QByteArray>{QByteArray("sample.txt\0", 11), QByteArray("new.txt\0", 8)})}};
        auto call = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.portal.Desktop"), QStringLiteral("/org/freedesktop/portal/desktop"), QStringLiteral("org.freedesktop.portal.FileChooser"), QStringLiteral("SaveFiles"));
        call.setArguments({QString(), QStringLiteral("Save files"), options});
        QDBusPendingCallWatcher pending(bus.asyncCall(call)); QTRY_VERIFY(pending.isFinished());
        QDBusPendingReply<QDBusObjectPath> reply = pending; QVERIFY2(!reply.isError(), qPrintable(reply.error().message()));
        QTRY_COMPARE(m_portal->dialogs().size(), 1); m_portal->dialogs().first()->accept();
        QTRY_VERIFY(m_received); QCOMPARE(m_response, uint(0));
        const auto uris = m_responseResults.value(QStringLiteral("uris")).toStringList(); QCOMPARE(uris.size(), 2);
        QCOMPARE(QUrl(uris[0]).fileName(), QStringLiteral("sample (1).txt")); QCOMPARE(QUrl(uris[1]).fileName(), QStringLiteral("new.txt"));
        QVERIFY(!QFile::exists(m_files.filePath(QStringLiteral("new.txt"))));
    }
    void cleanupTestCase()
    {
        if (m_externalPid) ::kill(pid_t(m_externalPid), SIGTERM);
        m_frontend.terminate(); if (!m_frontend.waitForFinished(3000)) { m_frontend.kill(); m_frontend.waitForFinished(); }
    }
    void externalProviderActivation()
    {
        auto bus = QDBusConnection::sessionBus();
        QVERIFY(m_portal->dialogs().isEmpty());
        bus.unregisterObject(QStringLiteral("/org/freedesktop/portal/desktop"));
        QVERIFY(bus.unregisterService(QStringLiteral("org.freedesktop.impl.portal.desktop.winix")));
        const auto activation = bus.interface()->startService(QStringLiteral("org.freedesktop.impl.portal.desktop.winix"));
        QVERIFY2(activation.isValid(), qPrintable(activation.error().message()));
        const auto pid = bus.interface()->servicePid(QStringLiteral("org.freedesktop.impl.portal.desktop.winix"));
        QVERIFY(pid.isValid()); m_externalPid = pid.value();
        QVERIFY(m_externalPid != uint(QCoreApplication::applicationPid()));
        QFile maps(QStringLiteral("/proc/%1/maps").arg(m_externalPid)); QVERIFY(maps.open(QIODevice::ReadOnly));
        QVERIFY(maps.readAll().contains("libwinixexplorerprivate.so"));
        // Keep listing jobs busy so closing an early request also exercises
        // KIO's last QEventLoopLocker release in the real service process.
        const QString busyFolder = m_files.filePath(QStringLiteral("lifetime"));
        QVERIFY(QDir().mkpath(busyFolder));
        for (int i = 0; i < 1500; ++i) {
            QFile file(busyFolder + QStringLiteral("/entry-%1.txt").arg(i));
            QVERIFY(file.open(QIODevice::WriteOnly));
        }
        QString sender = bus.baseService().mid(1); sender.replace(QLatin1Char('.'), QLatin1Char('_'));
        for (int iteration = 0; iteration < 6; ++iteration) {
            const QString token = QStringLiteral("external_provider_%1").arg(iteration);
            const QString path = QStringLiteral("/org/freedesktop/portal/desktop/request/") + sender + QLatin1Char('/') + token;
            const QString method = iteration % 2 ? QStringLiteral("SaveFile") : QStringLiteral("OpenFile");
            auto open = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.portal.Desktop"), QStringLiteral("/org/freedesktop/portal/desktop"), QStringLiteral("org.freedesktop.portal.FileChooser"), method);
            open.setArguments({QString(), QStringLiteral("External provider"), QVariantMap{{QStringLiteral("handle_token"), token}, {QStringLiteral("current_folder"), QFile::encodeName(busyFolder)}}});
            QDBusPendingCallWatcher pending(bus.asyncCall(open)); QTRY_VERIFY_WITH_TIMEOUT(pending.isFinished(), 5000);
            QDBusPendingReply<QDBusObjectPath> reply = pending; QVERIFY2(!reply.isError(), qPrintable(reply.error().message())); QCOMPARE(reply.value().path(), path);
            auto introspect = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.impl.portal.desktop.winix"), path, QStringLiteral("org.freedesktop.DBus.Introspectable"), QStringLiteral("Introspect"));
            auto hasRequest = [&] { const auto answer = bus.call(introspect, QDBus::Block, 1000); return !answer.arguments().isEmpty() && answer.arguments().first().toString().contains(QStringLiteral("org.freedesktop.impl.portal.Request")); };
            QTRY_VERIFY_WITH_TIMEOUT(hasRequest(), 5000);
            if (iteration == 0 && !qEnvironmentVariableIsEmpty("WINIX_CHOOSER_REQUIRE_UI")) {
                QFile loaded(QStringLiteral("/proc/%1/maps").arg(m_externalPid));
                QVERIFY(loaded.open(QIODevice::ReadOnly));
                const auto modules = loaded.readAll();
                for (const auto *module : {"ribbon.so", "winixpreview.so", "explorer-experience.so"})
                    QVERIFY2(modules.contains(module), module);
            }
            auto close = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.portal.Desktop"), path, QStringLiteral("org.freedesktop.portal.Request"), QStringLiteral("Close"));
            const auto closed = bus.call(close, QDBus::Block, 3000); QVERIFY(closed.type() != QDBusMessage::ErrorMessage);
            QTRY_VERIFY_WITH_TIMEOUT(!hasRequest(), 3000);
            QTest::qWait(250);
            const auto stillRunning = bus.interface()->servicePid(QStringLiteral("org.freedesktop.impl.portal.desktop.winix"));
            QVERIFY2(stillRunning.isValid(), "The provider exited after a request closed");
            QCOMPARE(stillRunning.value(), m_externalPid);
        }
    }
};
QTEST_MAIN(NativeIntegrationTest)
#include "nativeintegrationtest.moc"
