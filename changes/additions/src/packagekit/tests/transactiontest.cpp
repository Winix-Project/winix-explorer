// SPDX-FileCopyrightText: 2026 JokanderX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "packagekit/transaction.h"
#include <QDBusContext>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QSignalSpy>
#include <QTest>

using WinixPackageKit::Transaction;

class Backend : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.PackageKit.Transaction")
public:
    QString method;
    QStringList strings, hints;
    qulonglong flags = 0;
    bool denied = false, failed = false, allowDeps = true, autoRemove = true;
    bool rejectNoDeps = false;
    bool denyRemovalOnly = false;
    QStringList removalPlan;
    QList<qulonglong> removalFlags;
    QList<bool> removalAllowsDeps;
    QString path;
    void result(const QString &name, qulonglong bits, const QStringList &values)
    {
        method = name; flags = bits; strings = values;
        if (denied) {
            sendErrorReply(QStringLiteral("org.freedesktop.PackageKit.Transaction.RefusedByPolicy"), QStringLiteral("denied"));
            return;
        }
        auto changed = QDBusMessage::createSignal(path, QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("PropertiesChanged"));
        changed.setArguments({QStringLiteral("org.freedesktop.PackageKit.Transaction"),
                              QVariantMap{{QStringLiteral("Percentage"), 42U}, {QStringLiteral("Speed"), QVariant::fromValue(1234ULL)}}, QStringList{}});
        QDBusConnection::sessionBus().send(changed);
        if (failed) {
            Q_EMIT ErrorCode(13, QStringLiteral("network failure"));
            Q_EMIT Finished(2, 1);
        } else {
            Q_EMIT Package(2, bits == WinixPackageKit::Installed ? QStringLiteral("example;1;amd64;installed")
                                                              : QStringLiteral("example;1;amd64;repo"), QStringLiteral("Example"));
            Q_EMIT Details({{QStringLiteral("package-id"), QStringLiteral("example;1;amd64;local")}});
            Q_EMIT Finished(1, 1);
            Q_EMIT Finished(1, 1); // Defensive: callers must receive a single result.
        }
    }
public Q_SLOTS:
    void SetHints(const QStringList &values) { hints = values; }
    void Resolve(qulonglong bits, const QStringList &values) { result(QStringLiteral("Resolve"), bits, values); }
    void InstallPackages(qulonglong bits, const QStringList &values) { result(QStringLiteral("InstallPackages"), bits, values); }
    void InstallFiles(qulonglong bits, const QStringList &values) { result(QStringLiteral("InstallFiles"), bits, values); }
    void GetDetailsLocal(const QStringList &values) { result(QStringLiteral("GetDetailsLocal"), 0, values); }
    void RemovePackages(qulonglong bits, const QStringList &values, bool deps, bool autoremove)
    {
        allowDeps = deps; autoRemove = autoremove;
        removalFlags.append(bits);
        removalAllowsDeps.append(deps);
        if (denyRemovalOnly) {
            sendErrorReply(QStringLiteral("org.freedesktop.PackageKit.Transaction.RefusedByPolicy"), QStringLiteral("denied"));
            return;
        }
        if (rejectNoDeps && !deps) {
            Q_EMIT ErrorCode(3, QStringLiteral("!allow_deps is not supported"));
            Q_EMIT Finished(2, 1);
            return;
        }
        if (bits & WinixPackageKit::Simulate) {
            for (const auto &id : removalPlan) Q_EMIT Package(6, id, QStringLiteral("Removal plan"));
            Q_EMIT Finished(1, 1);
            return;
        }
        result(QStringLiteral("RemovePackages"), bits, values);
    }
Q_SIGNALS:
    void Package(uint info, const QString &id, const QString &summary);
    void Details(const QVariantMap &values);
    void ErrorCode(uint code, const QString &details);
    void Finished(uint status, uint runtime);
};

class Daemon : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.PackageKit")
public:
    Backend backend;
public Q_SLOTS:
    QDBusObjectPath CreateTransaction() { return QDBusObjectPath(backend.path); }
};

class TransactionTest : public QObject
{
    Q_OBJECT
    Daemon daemon;
private Q_SLOTS:
    void initTestCase()
    {
        auto bus = QDBusConnection::sessionBus();
        QVERIFY(bus.isConnected());
        QVERIFY(bus.registerService(QStringLiteral("org.freedesktop.PackageKit")));
        daemon.backend.path = QStringLiteral("/org/freedesktop/PackageKit/transactions/test1");
        QVERIFY(bus.registerObject(QStringLiteral("/org/freedesktop/PackageKit"), &daemon, QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerObject(daemon.backend.path, &daemon.backend, QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals));
    }
    void operation_data()
    {
        QTest::addColumn<QString>("method");
        for (const auto &method : {"Resolve", "InstallPackages", "InstallFiles", "GetDetailsLocal", "RemovePackages"}) {
            QTest::newRow(method) << QString::fromLatin1(method);
        }
    }
    void operation()
    {
        QFETCH(QString, method);
        Transaction transaction(nullptr, QDBusConnection::sessionBus());
        QSignalSpy finished(&transaction, &Transaction::finished), packages(&transaction, &Transaction::packageFound);
        QSignalSpy details(&transaction, &Transaction::detailsFound), progress(&transaction, &Transaction::progress);
        const QStringList values{QStringLiteral("example with spaces")};
        const qulonglong bits = method == QStringLiteral("Resolve") ? WinixPackageKit::NoFilter
            : method == QStringLiteral("InstallPackages") || method == QStringLiteral("RemovePackages")
            ? WinixPackageKit::OnlyTrusted : WinixPackageKit::NoFlags;
        QVariantList arguments{QVariant::fromValue(bits), values};
        if (method == QStringLiteral("GetDetailsLocal")) arguments = {values};
        if (method == QStringLiteral("RemovePackages")) arguments += QVariantList{false, false};
        transaction.start(method, arguments);
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(finished[0][0].toUInt(), 1U);
        QVERIFY(finished[0][1].toString().isEmpty());
        QCOMPARE(daemon.backend.method, method);
        QCOMPARE(daemon.backend.strings, values);
        QCOMPARE(daemon.backend.hints, QStringList{QStringLiteral("interactive=true")});
        if (method != QStringLiteral("GetDetailsLocal")) QCOMPARE(daemon.backend.flags, bits);
        if (method == QStringLiteral("RemovePackages")) { QVERIFY(!daemon.backend.allowDeps); QVERIFY(!daemon.backend.autoRemove); }
        QCOMPARE(packages.count(), 1);
        QCOMPARE(details.count(), 1);
        QCOMPARE(details[0][0].toMap().value(QStringLiteral("package-id")).toString(), QStringLiteral("example;1;amd64;local"));
        QCOMPARE(progress.count(), 1);
        QCOMPARE(progress[0][0].toUInt(), 42U);
        QCOMPARE(progress[0][1].toULongLong(), 1234ULL);
        QTest::qWait(10);
        QCOMPARE(finished.count(), 1);
    }
    void backendError()
    {
        daemon.backend.failed = true;
        Transaction transaction(nullptr, QDBusConnection::sessionBus());
        QSignalSpy finished(&transaction, &Transaction::finished);
        transaction.start(QStringLiteral("Resolve"), {QVariant::fromValue(WinixPackageKit::NoFilter), QStringList{QStringLiteral("example")}});
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(finished[0][0].toUInt(), 2U);
        QCOMPARE(finished[0][1].toString(), QStringLiteral("13"));
        QCOMPARE(finished[0][2].toString(), QStringLiteral("network failure"));
        daemon.backend.failed = false;
    }
    void removalFallback_data()
    {
        QTest::addColumn<QStringList>("plan");
        QTest::addColumn<bool>("accepted");
        const QString target = QStringLiteral("example;1;amd64;installed");
        QTest::newRow("exact installed package") << QStringList{target} << true;
        QTest::newRow("dependent package") << QStringList{target, QStringLiteral("dependent;2;amd64;installed")} << false;
        QTest::newRow("empty plan") << QStringList{} << false;
        QTest::newRow("different architecture") << QStringList{QStringLiteral("example;1;arm64;installed")} << false;
    }
    void removalFallback()
    {
        QFETCH(QStringList, plan);
        QFETCH(bool, accepted);
        daemon.backend.rejectNoDeps = true;
        daemon.backend.removalPlan = plan;
        daemon.backend.removalFlags.clear();
        daemon.backend.removalAllowsDeps.clear();
        WinixPackageKit::Removal removal(nullptr, QDBusConnection::sessionBus());
        QSignalSpy finished(&removal, &WinixPackageKit::Removal::finished);
        removal.start(QStringLiteral("example;1;amd64;local"));
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(finished[0][0].toUInt(), accepted ? 1U : 2U);
        QCOMPARE(daemon.backend.removalFlags.size(), accepted ? 3 : 2);
        QCOMPARE(daemon.backend.removalFlags[0], WinixPackageKit::OnlyTrusted);
        QCOMPARE(daemon.backend.removalFlags[1], WinixPackageKit::OnlyTrusted | WinixPackageKit::Simulate);
        QVERIFY(!daemon.backend.removalAllowsDeps[0]);
        QVERIFY(daemon.backend.removalAllowsDeps[1]);
        QVERIFY(!daemon.backend.autoRemove);
        if (accepted) {
            QCOMPARE(daemon.backend.strings, QStringList{QStringLiteral("example;1;amd64;installed")});
            QCOMPARE(daemon.backend.removalFlags[2], WinixPackageKit::OnlyTrusted);
            QVERIFY(daemon.backend.removalAllowsDeps[2]);
        } else {
            QCOMPARE(finished[0][1].toString(), QStringLiteral("DependencyRemovalRequired"));
        }
        daemon.backend.rejectNoDeps = false;
        daemon.backend.removalPlan.clear();
    }
    void deniedRemovalDoesNotFallback()
    {
        daemon.backend.denyRemovalOnly = true;
        daemon.backend.removalFlags.clear();
        WinixPackageKit::Removal removal(nullptr, QDBusConnection::sessionBus());
        QSignalSpy finished(&removal, &WinixPackageKit::Removal::finished);
        removal.start(QStringLiteral("example;1;amd64;installed"));
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(daemon.backend.removalFlags.size(), 1);
        QVERIFY(finished[0][1].toString().contains(QStringLiteral("RefusedByPolicy")));
        daemon.backend.denyRemovalOnly = false;
    }
    void denied()
    {
        daemon.backend.denied = true;
        Transaction transaction(nullptr, QDBusConnection::sessionBus());
        QSignalSpy finished(&transaction, &Transaction::finished);
        transaction.start(QStringLiteral("InstallFiles"), {QVariant::fromValue(WinixPackageKit::NoFlags), QStringList{QStringLiteral("/tmp/example.deb")}});
        QTRY_COMPARE(finished.count(), 1);
        QVERIFY(finished[0][1].toString().contains(QStringLiteral("RefusedByPolicy")));
        QCOMPARE(finished[0][2].toString(), QStringLiteral("denied"));
        daemon.backend.denied = false;
    }
    void missingDaemon()
    {
        QVERIFY(QDBusConnection::sessionBus().unregisterService(QStringLiteral("org.freedesktop.PackageKit")));
        Transaction transaction(nullptr, QDBusConnection::sessionBus());
        QSignalSpy finished(&transaction, &Transaction::finished);
        transaction.start(QStringLiteral("Resolve"), {QVariant::fromValue(WinixPackageKit::NoFilter), QStringList{QStringLiteral("example")}});
        QTRY_COMPARE(finished.count(), 1);
        QVERIFY(!finished[0][1].toString().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TransactionTest)
#include "transactiontest.moc"
