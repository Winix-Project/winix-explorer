// SPDX-License-Identifier: GPL-2.0-or-later
// Exercise the real executable across QApplication construction and D-Bus reuse.
#include "appidentity.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QElapsedTimer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

class ExistingWindow : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.winix.Explorer.MainWindow")
public:
    QStringList opened;
    QStringList tokens;

public Q_SLOTS:
    bool isActiveWindow() { return true; }
    bool isUrlOpen(const QString &) { return true; }
    void openDirectories(const QStringList &urls, bool) { opened.append(urls); }
    void activateWindow(const QString &token) { tokens.append(token); }
};

class StartupActivationTest : public QObject
{
    Q_OBJECT
private:
    ExistingWindow window;

    QProcessEnvironment environment(const QTemporaryDir &profile) const
    {
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("HOME"), profile.path());
        for (const QString &kind : {QStringLiteral("CONFIG"), QStringLiteral("DATA"), QStringLiteral("CACHE"), QStringLiteral("STATE")}) {
            env.insert(QStringLiteral("XDG_%1_HOME").arg(kind), profile.filePath(kind.toLower()));
        }
        env.insert(QStringLiteral("XDG_CONFIG_DIRS"), profile.filePath(QStringLiteral("empty-config")));
        env.insert(QStringLiteral("WINIXCOPY_PREFIX"), profile.filePath(QStringLiteral("absent-copy")));
        env.insert(QStringLiteral("QT_QPA_PLATFORMTHEME"), QString());
        env.insert(QStringLiteral("QT_STYLE_OVERRIDE"), QStringLiteral("Fusion"));
        env.insert(QStringLiteral("QT_QPA_PLATFORM"), qEnvironmentVariable("WINIX_STARTUP_TEST_PLATFORM", "offscreen"));
        env.remove(QStringLiteral("DESKTOP_STARTUP_ID"));
        env.remove(QStringLiteral("XDG_ACTIVATION_TOKEN"));
        return env;
    }

private Q_SLOTS:
    void initTestCase()
    {
        auto bus = QDBusConnection::sessionBus();
        QVERIFY2(bus.isConnected(), "Run this test inside dbus-run-session");
        QVERIFY(bus.registerService(WinixExplorer::AppIdentity::dbusService + QStringLiteral("-startup-test")));
        QVERIFY(bus.registerObject(WinixExplorer::AppIdentity::mainWindowPath, &window, QDBusConnection::ExportAllSlots));
    }

    void init()
    {
        window.opened.clear();
        window.tokens.clear();
    }

    void forwardsStartupToken_data()
    {
        QTest::addColumn<QString>("startupId");
        QTest::addColumn<QString>("waylandToken");
        QTest::newRow("without-token") << QString() << QString();
        QTest::newRow("x11-token") << QStringLiteral("winix-test_TIME123456") << QString();
        QTest::newRow("wayland-token") << QString() << QStringLiteral("winix-wayland-token");
        QTest::newRow("both-tokens") << QStringLiteral("winix-test_TIME654321") << QStringLiteral("winix-wayland-token-2");
    }

    void forwardsStartupToken()
    {
        QFETCH(QString, startupId);
        QFETCH(QString, waylandToken);
        QTemporaryDir profile;
        QVERIFY(profile.isValid());
        auto env = environment(profile);
        if (!startupId.isEmpty()) env.insert(QStringLiteral("DESKTOP_STARTUP_ID"), startupId);
        if (!waylandToken.isEmpty()) env.insert(QStringLiteral("XDG_ACTIVATION_TOKEN"), waylandToken);
        QProcess child;
        child.setProcessEnvironment(env);
        const QString url = QUrl::fromLocalFile(profile.path()).toString();
        child.start(QStringLiteral(WINIX_STARTUP_EXECUTABLE), {url});
        QVERIFY(child.waitForStarted());
        QElapsedTimer timer;
        timer.start();
        while (child.state() != QProcess::NotRunning && timer.elapsed() < 15000) QTest::qWait(20);
        const QByteArray diagnostic = child.readAllStandardError() + child.readAllStandardOutput();
        QVERIFY2(child.state() == QProcess::NotRunning, diagnostic.constData());
        QCOMPARE(child.exitStatus(), QProcess::NormalExit);
        QVERIFY2(child.exitCode() == 0, diagnostic.constData());
        QCOMPARE(window.opened, QStringList{url});
        const QString platform = env.value(QStringLiteral("QT_QPA_PLATFORM"));
        const QString expected = platform == QLatin1String("xcb") ? startupId
            : platform == QLatin1String("wayland") ? waylandToken : QString();
        QCOMPARE(window.tokens, QStringList{expected});
    }

    void explicitNewWindowDoesNotReuseExistingWindow()
    {
        QTemporaryDir profile;
        QVERIFY(profile.isValid());
        auto env = environment(profile);
        env.insert(QStringLiteral("DESKTOP_STARTUP_ID"), QStringLiteral("winix-new-window_TIME123456"));
        QProcess child;
        child.setProcessEnvironment(env);
        child.start(QStringLiteral(WINIX_STARTUP_EXECUTABLE), {QStringLiteral("--new-window"), profile.path()});
        const auto cleanup = qScopeGuard([&child] {
            if (child.state() != QProcess::NotRunning) {
                child.terminate();
                if (!child.waitForFinished(5000)) { child.kill(); child.waitForFinished(); }
            }
        });
        QVERIFY(child.waitForStarted());
        const QString service = WinixExplorer::AppIdentity::dbusService + QLatin1Char('-') + QString::number(child.processId());
        QTRY_VERIFY_WITH_TIMEOUT(child.state() == QProcess::NotRunning
            || QDBusConnection::sessionBus().interface()->isServiceRegistered(service).value(), 15000);
        const QByteArray diagnostic = child.readAllStandardError() + child.readAllStandardOutput();
        QVERIFY2(child.state() == QProcess::Running, diagnostic.constData());
        QVERIFY(QDBusConnection::sessionBus().interface()->isServiceRegistered(service).value());
        QVERIFY(window.opened.isEmpty());
        QVERIFY(window.tokens.isEmpty());
    }
};

QTEST_GUILESS_MAIN(StartupActivationTest)
#include "startupactivationtest.moc"
