// SPDX-License-Identifier: GPL-2.0-or-later
#include "testprofile.h"
#include "views/networklocationactions.h"
#include "views/thispcmenuactions.h"
#include "storage/networklocations.h"
#include "storage/placesgrouping.h"

#include <KConfigGroup>
#include <KDesktopFile>
#include <KFilePlacesModel>
#include <KSharedConfig>

#include <QApplication>
#include <QClipboard>
#include <QCryptographicHash>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVirtualObject>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QProcess>
#include <QPointer>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

class FuseFixture : public QDBusVirtualObject
{
public:
    QString directory;
    QString error;
    QString errorName = QStringLiteral("org.kde.KIOFuse.Error");
    bool failOnce = false;
    QStringList requests;
    QString introspect(const QString &) const override { return {}; }
    bool handleMessage(const QDBusMessage &message, const QDBusConnection &bus) override
    {
        if (message.interface() != QLatin1String("org.kde.KIOFuse.VFS") || message.member() != QLatin1String("mountUrl")) return false;
        requests.append(message.arguments().first().toString());
        bus.send(error.isEmpty() ? message.createReply(directory) : message.createErrorReply(errorName, error));
        if (failOnce) error.clear();
        return true;
    }
};

class NetworkLocationActionsTest : public QObject
{
    Q_OBJECT
    QTemporaryDir scratch;
    FuseFixture fuse;
    QString shortcutPath;
    QString shortcutId;
    const QUrl remote{QStringLiteral("smb://alice:secret@example.test/share/a%20folder")};
    QString output;

    QAction *action(QMenu &menu, const QString &command)
    {
        for (auto *entry : menu.actions()) {
            if (entry->property("winixexplorerXplorerContextCommand").toString() == command) return entry;
        }
        return nullptr;
    }
    QByteArray terminalOutput()
    {
        QFile file(output);
        return file.open(QIODevice::ReadOnly) ? file.readAll().trimmed() : QByteArray{};
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(scratch.isValid());
        auto bus = QDBusConnection::sessionBus();
        QVERIFY(bus.registerService(QStringLiteral("org.kde.plasmashell")));
        QVERIFY(bus.registerService(QStringLiteral("org.kde.ActivityManager")));
        QVERIFY(bus.registerService(QStringLiteral("org.kde.kded6")));
        QVERIFY(bus.registerService(QStringLiteral("org.freedesktop.Notifications")));
        QVERIFY(bus.registerService(QStringLiteral("org.kde.KIOFuse")));
        QVERIFY(bus.registerVirtualObject(QStringLiteral("/org/kde/KIOFuse"), &fuse));
        fuse.directory = scratch.path() + QStringLiteral("/mounted share عربية");
        QVERIFY(QDir().mkpath(fuse.directory));
        output = scratch.path() + QStringLiteral("/terminal-cwd");
        qputenv("WINIX_NETWORK_TERMINAL_OUTPUT", output.toUtf8());
        const QString script = scratch.path() + QStringLiteral("/terminal-probe");
        QFile terminal(script);
        QVERIFY(terminal.open(QIODevice::WriteOnly));
        terminal.write("#!/bin/sh\npwd > \"$WINIX_NETWORK_TERMINAL_OUTPUT\"\n");
        terminal.close();
        QVERIFY(terminal.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        auto config = KSharedConfig::openConfig();
        config->group(QStringLiteral("General")).writeEntry("TerminalApplication", script);
        config->group(QStringLiteral("General")).writeEntry("TerminalService", QString{});
        QVERIFY(config->sync());
    }

    void init()
    {
        QFile::remove(output);
        fuse.requests.clear();
        fuse.error.clear();
        fuse.errorName = QStringLiteral("org.kde.KIOFuse.Error");
        fuse.failOnce = false;
        fuse.directory = scratch.path() + QStringLiteral("/mounted share عربية");
        const QString directory = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/remoteview");
        QVERIFY(QDir().mkpath(directory));
        const QString file = QString::fromLatin1(QTest::currentTestFunction()) + QStringLiteral(".desktop");
        shortcutPath = directory + QLatin1Char('/') + file;
        shortcutId = QStringLiteral("network:") + QString::fromLatin1(QCryptographicHash::hash(file.toUtf8(), QCryptographicHash::Sha256).toHex());
        KDesktopFile shortcut(shortcutPath);
        auto group = shortcut.desktopGroup();
        group.writeEntry("Type", "Link");
        group.writeEntry("Name", "Network fixture");
        group.writeEntry("URL", remote.toString(QUrl::FullyEncoded));
        group.writeEntry("Icon", "folder-network");
        group.writeEntry("X-Fixture", "preserve this");
        QVERIFY(shortcut.sync());
        QTRY_COMPARE(NetworkLocations::instance().location(shortcutId).url, remote);
    }

    void refusesNewPlaintextPasswords()
    {
        auto &network = NetworkLocations::instance();
        const QUrl replacement(QStringLiteral("sftp://bob:new-secret@example.test/new-folder"));
        QVERIFY(!network.updateShortcut(shortcutId, QStringLiteral("Changed"), replacement).isEmpty());
        QCOMPARE(network.location(shortcutId).url, remote);
        KDesktopFile unchanged(shortcutPath);
        QCOMPARE(unchanged.readUrl(), remote.toString(QUrl::FullyEncoded));
        QCOMPARE(unchanged.readName(), QStringLiteral("Network fixture"));

        // KNetAttach may have stored credentials already. A name-only edit
        // preserves that existing connection, without accepting new secrets.
        QVERIFY(network.updateShortcut(shortcutId, QStringLiteral("Renamed"), remote).isEmpty());
        QCOMPARE(network.location(shortcutId).url, remote);
        QVERIFY(network.updateShortcut(shortcutId, QStringLiteral("Changed"), replacement.adjusted(QUrl::RemovePassword)).isEmpty());
        KDesktopFile saved(shortcutPath);
        QCOMPARE(QUrl(saved.readUrl()).password(), QString());
    }

    void editsShortcutAndRejectsInvalidTargets()
    {
        auto &network = NetworkLocations::instance();
        const auto replacement = QUrl(QStringLiteral("sftp://bob@example.test:2222/new%20folder"));
        QVERIFY(!network.updateShortcut(shortcutId, {}, replacement).isEmpty());
        QVERIFY(!network.updateShortcut(shortcutId, QStringLiteral("Name"), QUrl::fromLocalFile(scratch.path())).isEmpty());
        QCOMPARE(network.location(shortcutId).url, remote);
        QVERIFY(network.updateShortcut(shortcutId, QStringLiteral("  اسم الشبكة  "), replacement).isEmpty());
        QCOMPARE(network.location(shortcutId).id, shortcutId);
        QCOMPARE(network.location(shortcutId).filePath, shortcutPath);
        QCOMPARE(network.location(shortcutId).name, QStringLiteral("اسم الشبكة"));
        KDesktopFile saved(shortcutPath);
        QCOMPARE(saved.readUrl(), replacement.toString(QUrl::FullyEncoded));
        QCOMPARE(saved.readIcon(), QStringLiteral("folder-network"));
        QCOMPARE(saved.desktopGroup().readEntry("X-Fixture"), QStringLiteral("preserve this"));
        const auto link = QFileInfo(shortcutPath).dir().filePath(QStringLiteral("symlink.desktop"));
        QVERIFY(QFile::link(shortcutPath, link));
        const auto linkId = QStringLiteral("network:") + QString::fromLatin1(QCryptographicHash::hash(QByteArray("symlink.desktop"), QCryptographicHash::Sha256).toHex());
        QTRY_VERIFY(!network.location(linkId).id.isEmpty());
        QVERIFY(!network.updateShortcut(linkId, QStringLiteral("Changed"), remote).isEmpty());
        QVERIFY(!network.updateShortcut(QStringLiteral("missing"), QStringLiteral("Changed"), remote).isEmpty());
        QCOMPARE(network.location(shortcutId).name, QStringLiteral("اسم الشبكة"));
    }

    void copiesAddressAndPinsWithoutDuplicates()
    {
        KFilePlacesModel places;
        QWidget parent;
        QMenu menu;
        ThisPc::addNetworkShortcutActions(menu, parent, places, shortcutId);
        QVERIFY(action(menu, QStringLiteral("copy address")));
        action(menu, QStringLiteral("copy address"))->trigger();
        QCOMPARE(QApplication::clipboard()->text(), remote.toString(QUrl::FullyEncoded | QUrl::RemovePassword));
        auto *pin = action(menu, QStringLiteral("pin"));
        QVERIFY(pin);
        pin->trigger();
        pin->trigger();
        int count = 0;
        QModelIndex found;
        const auto update = [&] {
            count = 0;
            for (int row = 0; row < places.rowCount(); ++row) {
                const auto index = places.index(row, 0);
                if (!places.isDevice(index) && (places.groupType(index) == KFilePlacesModel::PlacesType || places.groupType(index) == KFilePlacesModel::RemoteType)
                    && places.url(index).matches(remote.adjusted(QUrl::RemovePassword), QUrl::StripTrailingSlash)) { ++count; found = index; }
            }
            return count;
        };
        QTRY_COMPARE(update(), 1);
        QCOMPARE(WinixExplorer::PlacesGrouping::type(places, found), KFilePlacesModel::PlacesType);
        places.setGroupHidden(KFilePlacesModel::RemoteType, true);
        pin->trigger();
        QTRY_VERIFY(!WinixExplorer::PlacesGrouping::hidden(places, found));
        QVERIFY(places.isGroupHidden(KFilePlacesModel::RemoteType));
        QVERIFY(WinixExplorer::PlacesGrouping::pinnedToPlaces(places, found));
        QCOMPARE(places.text(found), QStringLiteral("Network fixture"));
        WinixExplorer::PlacesGrouping::setHidden(places, found, true);
        pin->trigger();
        QTRY_VERIFY(!WinixExplorer::PlacesGrouping::hidden(places, found));
        QCOMPARE(update(), 1);
    }

    void parentCanDisappearDuringDialog_data()
    {
        QTest::addColumn<QString>("command");
        QTest::addColumn<QString>("dialogName");
        QTest::newRow("properties") << QStringLiteral("properties") << QStringLiteral("networkLocationProperties");
        QTest::newRow("edit") << QStringLiteral("edit network location") << QStringLiteral("editNetworkLocation");
    }

    void parentCanDisappearDuringDialog()
    {
        QFETCH(QString, command);
        QFETCH(QString, dialogName);
        KFilePlacesModel places;
        QPointer<QWidget> parent(new QWidget);
        QMenu menu;
        ThisPc::addNetworkShortcutActions(menu, *parent, places, shortcutId);
        bool opened = false;
        QTimer::singleShot(0, parent, [&] {
            opened = parent->findChild<QDialog *>(dialogName) != nullptr;
            delete parent.data();
        });
        QVERIFY(action(menu, command));
        action(menu, command)->trigger();
        QVERIFY(opened);
        QVERIFY(parent.isNull());
    }

    void propertiesAndEditDialogs()
    {
        KFilePlacesModel places;
        QWidget parent;
        QMenu menu;
        ThisPc::addNetworkShortcutActions(menu, parent, places, shortcutId);
        bool inspected = false;
        QTimer::singleShot(0, &parent, [&] {
            auto *dialog = parent.findChild<QDialog *>(QStringLiteral("networkLocationProperties"));
            if (!dialog) return;
            const auto address = dialog->findChild<QLineEdit *>(QStringLiteral("networkLocationAddress"));
            const auto protocol = dialog->findChild<QLineEdit *>(QStringLiteral("networkLocationProtocol"));
            inspected = address && address->isReadOnly() && !address->text().contains(QStringLiteral("secret"))
                && protocol && protocol->text() == QLatin1String("SMB");
            dialog->reject();
        });
        QVERIFY(action(menu, QStringLiteral("properties")));
        action(menu, QStringLiteral("properties"))->trigger();
        QVERIFY(inspected);
        bool edited = false;
        QTimer::singleShot(0, &parent, [&] {
            auto *dialog = parent.findChild<QDialog *>(QStringLiteral("editNetworkLocation"));
            if (!dialog) return;
            auto *name = dialog->findChild<QLineEdit *>(QStringLiteral("networkLocationName"));
            auto *address = dialog->findChild<QLineEdit *>(QStringLiteral("networkLocationAddress"));
            auto *buttons = dialog->findChild<QDialogButtonBox *>();
            if (name && address && buttons) {
                name->setText(QStringLiteral("Renamed network"));
                buttons->button(QDialogButtonBox::Save)->click();
                edited = dialog->result() == QDialog::Accepted;
            }
            dialog->reject();
        });
        QVERIFY(action(menu, QStringLiteral("edit network location")));
        action(menu, QStringLiteral("edit network location"))->trigger();
        QVERIFY(edited);
        QCOMPARE(NetworkLocations::instance().location(shortcutId).name, QStringLiteral("Renamed network"));
        QCOMPARE(NetworkLocations::instance().location(shortcutId).url, remote);
    }

    void terminalUsesFuseMount()
    {
        QWidget parent;
        QMenu menu;
        auto *terminal = ThisPc::addOpenTerminalAction(menu, parent, remote);
        QVERIFY(terminal && terminal->isEnabled());
        terminal->trigger();
        QTRY_COMPARE(fuse.requests, QStringList{remote.toString(QUrl::FullyEncoded)});
        QTRY_COMPARE(terminalOutput(), fuse.directory.toUtf8());
    }

    void copiesRealLocalMapping()
    {
        QWidget parent;
        KFilePlacesModel places;
        QMenu menu;
        ThisPc::addNetworkShortcutActions(menu, parent, places, shortcutId);
        auto *copy = action(menu, QStringLiteral("copy local path"));
        QVERIFY(copy && copy->isEnabled());
        QApplication::clipboard()->setText(QStringLiteral("unchanged until mapped"));
        copy->trigger();
        QTRY_COMPARE(QApplication::clipboard()->text(), fuse.directory);
        QCOMPARE(fuse.requests, QStringList{remote.toString(QUrl::FullyEncoded)});
    }

    void nativeAccessCheckRetriesFailedFuseRequest()
    {
        QProcess server;
        server.start(QStringLiteral("/usr/bin/python3"), {QStringLiteral("-u"), QStringLiteral("-c"), QStringLiteral(
            "from http.server import HTTPServer, BaseHTTPRequestHandler\n"
            "class Handler(BaseHTTPRequestHandler):\n"
            " def do_HEAD(self):\n"
            "  self.send_response(200); self.send_header('Content-Length', '0'); self.end_headers()\n"
            " def do_GET(self): self.do_HEAD()\n"
            " def log_message(self,*args): pass\n"
            "server=HTTPServer(('127.0.0.1',0),Handler)\n"
            "print(server.server_port,flush=True)\n"
            "server.serve_forever()\n")});
        QVERIFY(server.waitForStarted());
        QVERIFY(server.waitForReadyRead());
        const auto port = server.readLine().trimmed().toUInt();
        QVERIFY(port > 0);
        fuse.error = QStringLiteral("Operation not permitted");
        fuse.errorName = QStringLiteral("org.kde.KIOFuse.VFS.Error.CannotMount");
        fuse.failOnce = true;
        QWidget parent;
        bool finished = false;
        const QUrl address(QStringLiteral("http://127.0.0.1:%1/share").arg(port));
        ThisPc::resolveNetworkLocalPath(parent, address, [&](const QString &path, const QString &error) {
            QCOMPARE(error, QString());
            QCOMPARE(path, fuse.directory);
            finished = true;
        });
        QTRY_VERIFY_WITH_TIMEOUT(finished, 10000);
        QCOMPARE(fuse.requests, (QStringList{address.toString(), address.toString()}));
        server.terminate();
        QVERIFY(server.waitForFinished());
    }

    void rejectsMissingLocalMapping()
    {
        QWidget parent;
        fuse.directory = scratch.path() + QStringLiteral("/missing-local-map");
        bool finished = false;
        ThisPc::resolveNetworkLocalPath(parent, remote, [&](const QString &path, const QString &error) {
            QVERIFY(path.isEmpty());
            QVERIFY(!error.isEmpty());
            finished = true;
        });
        QTRY_VERIFY(finished);
    }

    void terminalFailureDoesNotOpenHome()
    {
        fuse.error = QStringLiteral("Fixture mount failed");
        QWidget parent;
        QMenu menu;
        bool errorShown = false;
        QTimer dismiss;
        connect(&dismiss, &QTimer::timeout, &parent, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog) return;
            for (const auto *label : dialog->findChildren<QLabel *>()) {
                if (label->text().contains(fuse.error)) { errorShown = true; dialog->reject(); break; }
            }
        });
        dismiss.start(10);
        auto *terminal = ThisPc::addOpenTerminalAction(menu, parent, remote);
        QVERIFY(terminal);
        terminal->trigger();
        QTRY_VERIFY(errorShown);
        QVERIFY(!QFileInfo::exists(output));
    }

    void localTerminalAndInvalidMount()
    {
        QWidget parent;
        QMenu menu;
        auto *terminal = ThisPc::addOpenTerminalAction(menu, parent, QUrl::fromLocalFile(fuse.directory));
        QVERIFY(terminal);
        terminal->trigger();
        QTRY_COMPARE(terminalOutput(), fuse.directory.toUtf8());
        QVERIFY(fuse.requests.isEmpty());
        QVERIFY(!ThisPc::addOpenTerminalAction(menu, parent, {}));
        QVERIFY(!ThisPc::addOpenTerminalAction(menu, parent, QUrl::fromLocalFile(scratch.path() + QStringLiteral("/missing"))));
    }
};

int main(int argc, char **argv)
{
    QTemporaryDir profile;
    if (!profile.isValid()) return 1;
    if (!prepareApplicationMenu(profile.path() + QStringLiteral("/CONFIG"))) return 1;
    for (const auto *part : {"CONFIG", "DATA", "CACHE", "STATE"}) {
        qputenv((QByteArray("XDG_") + part + "_HOME").constData(), (profile.path() + QLatin1Char('/') + QString::fromLatin1(part)).toUtf8());
    }
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("winixexplorer-network-menu-test"));
    NetworkLocationActionsTest test;
    return QTest::qExec(&test, argc, argv);
}
#include "networklocationactionstest.moc"
