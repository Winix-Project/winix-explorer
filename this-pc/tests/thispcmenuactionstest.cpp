// SPDX-License-Identifier: GPL-2.0-or-later
#include "testprofile.h"
#include "views/thispcmenuactions.h"
#include "views/driveletterdialog.h"
#include "storage/driveletters.h"

#include <KConfigGroup>
#include "plugins/registeredvolumeurl.h"
#include <KDesktopFile>
#include <KFilePlacesModel>
#include <KIO/DesktopExecParser>
#include <KService>

#include <QApplication>
#include <QComboBox>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVirtualObject>
#include <QDir>
#include <QImage>
#include <QInputDialog>
#include <QMenu>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

class LinkingFixture : public QDBusVirtualObject
{
public:
    QList<QDBusMessage> calls;
    QString introspect(const QString &) const override { return {}; }
    bool handleMessage(const QDBusMessage &message, const QDBusConnection &bus) override
    {
        if (message.interface() != QLatin1String("org.kde.ActivityManager.ResourcesLinking")) return false;
        calls.append(message);
        bus.send(message.createReply());
        return true;
    }
};

class MenuActionsTest : public QObject
{
    Q_OBJECT
    LinkingFixture linking;
    QIcon driveIcon;

    QAction *action(QMenu &menu, const QString &command)
    {
        for (auto *action : menu.actions()) {
            if (action->property("winixexplorerXplorerContextCommand").toString() == command) return action;
        }
        return nullptr;
    }

    QModelIndex pin(const KFilePlacesModel &places, const QUrl &url)
    {
        for (int row = 0; row < places.rowCount(); ++row) {
            const auto index = places.index(row, 0);
            if (places.groupType(index) == KFilePlacesModel::PlacesType && !places.isDevice(index)
                && places.url(index).matches(url, QUrl::StripTrailingSlash)) return index;
        }
        return {};
    }

    int pinCount(const KFilePlacesModel &places, const QUrl &url)
    {
        int count = 0;
        for (int row = 0; row < places.rowCount(); ++row) {
            const auto index = places.index(row, 0);
            count += places.groupType(index) == KFilePlacesModel::PlacesType && !places.isDevice(index)
                && places.url(index).matches(url, QUrl::StripTrailingSlash);
        }
        return count;
    }

private Q_SLOTS:
    void initTestCase()
    {
        auto bus = QDBusConnection::sessionBus();
        QVERIFY(bus.registerService(QStringLiteral("org.kde.plasmashell")));
        QVERIFY(bus.registerService(QStringLiteral("org.kde.ActivityManager")));
        QVERIFY(bus.registerVirtualObject(QStringLiteral("/ActivityManager/Resources/Linking"), &linking));
        QPixmap image(128, 128);
        image.fill(QColor("#1d82cc"));
        driveIcon = QIcon(image);
        DriveLetters::instance().update({});
    }

    void driveMetadata_data()
    {
        QTest::addColumn<bool>("letters");
        QTest::addColumn<bool>("devices");
        QTest::addColumn<QString>("expected");
        QTest::newRow("letter-device") << true << true << QStringLiteral("System (C: sda2)");
        QTest::newRow("letter") << true << false << QStringLiteral("System (C:)");
        QTest::newRow("device") << false << true << QStringLiteral("System (sda2)");
        QTest::newRow("name") << false << false << QStringLiteral("System");
    }

    void driveMetadata()
    {
        QFETCH(bool, letters);
        QFETCH(bool, devices);
        QFETCH(QString, expected);
        auto &driveLetters = DriveLetters::instance();
        driveLetters.setDisplayOptions(letters, devices);
        const DriveLetters::Label label{driveLetters.system().id, QStringLiteral("/dev/sda2"), QStringLiteral("System")};
        QCOMPARE(driveLetters.displayName({}, label), expected);
        KFilePlacesModel places;
        QWidget parent;
        const QUrl root = QUrl::fromLocalFile(QStringLiteral("/"));
        QMenu menu;
        ThisPc::addDriveMenuActions(menu, parent, places, root, expected, driveIcon);
        QVERIFY(action(menu, QStringLiteral("pin")));
        action(menu, QStringLiteral("pin"))->trigger();
        QTRY_COMPARE(pinCount(places, root), 1);
        QCOMPARE(places.text(pin(places, root)), expected);
        const QString placesIcon = pin(places, root).data(KFilePlacesModel::IconNameRole).toString();
        QVERIFY(QFileInfo::exists(placesIcon));
        QCOMPARE(QImage(placesIcon).convertToFormat(QImage::Format_ARGB32),
                 driveIcon.pixmap(128, 128).toImage().convertToFormat(QImage::Format_ARGB32));
        places.setPlaceHidden(pin(places, root), true);
        places.setGroupHidden(KFilePlacesModel::PlacesType, true);
        action(menu, QStringLiteral("pin"))->trigger();
        QTRY_VERIFY(!places.isHidden(pin(places, root)) && !places.isGroupHidden(KFilePlacesModel::PlacesType));
        QCOMPARE(pinCount(places, root), 1);
        linking.calls.clear();
        QVERIFY(action(menu, QStringLiteral("start")));
        action(menu, QStringLiteral("start"))->trigger();
        QTRY_COMPARE(linking.calls.size(), 2);
        const auto args = linking.calls.first().arguments();
        QCOMPARE(args.first().toString(), QStringLiteral("org.kde.plasma.favorites.applications"));
        QCOMPARE(args.last().toString(), QStringLiteral(":current"));
        const QString resource = args.at(1).toString();
        QVERIFY(resource.startsWith(QStringLiteral("applications:")));
        const auto service = KService::serviceByStorageId(resource.mid(13));
        QVERIFY(service);
        const QString launcher = service->entryPath();
        QVERIFY(service && service->isValid());
        QTRY_COMPARE(KService::serviceByStorageId(resource.mid(13))->name(), expected);
        QCOMPARE(service->icon(), placesIcon);
        QVERIFY(service->noDisplay());
        KIO::DesktopExecParser parser(*service, {});
        QCOMPARE(parser.resultingArguments(), QStringList({QCoreApplication::applicationFilePath(), root.toString(QUrl::FullyEncoded)}));
        QCOMPARE(linking.calls.last().member(), QStringLiteral("UnlinkResourceFromActivity"));
        QCOMPARE(linking.calls.last().arguments(), QList<QVariant>({QStringLiteral("org.kde.plasma.favorites.documents"), root.toString(), QStringLiteral(":current")}));
        linking.calls.clear();
        action(menu, QStringLiteral("start"))->trigger();
        QTRY_COMPARE(linking.calls.size(), 2);
        QCOMPARE(linking.calls.first().arguments().at(1).toString(), resource);
        QCOMPARE(QDir(QFileInfo(launcher).absolutePath()).entryList({QStringLiteral("org.winix.drive-*.desktop")}, QDir::Files).size(), 1);
    }

    void registeredVolumeUrls()
    {
        const QString id = QStringLiteral("3b4a97f8-a0c9-4110-9b9a-438b77cbab1a");
        const auto url = WinixExplorer::RegisteredVolumeUrl::url(id);
        QCOMPARE(url.toString(), QStringLiteral("thispc:/volumes/") + id);
        QCOMPARE(WinixExplorer::RegisteredVolumeUrl::id(url), id);
        for (const auto &invalid : {QStringLiteral("thispc:/"), QStringLiteral("thispc:/volumes/not-a-volume"),
                                   QStringLiteral("thispc://server/volumes/") + id, url.toString() + QStringLiteral("?source=/dev/sda"),
                                   url.toString() + QStringLiteral("#fragment"), url.toString() + QStringLiteral("/child"),
                                   QStringLiteral("file:/volumes/") + id}) {
            QVERIFY2(WinixExplorer::RegisteredVolumeUrl::id(QUrl(invalid)).isEmpty(), qPrintable(invalid));
        }
        QVERIFY(WinixExplorer::RegisteredVolumeUrl::url(QStringLiteral("../sda")).isEmpty());
    }

    void registeredVolumePins()
    {
        const auto url = WinixExplorer::RegisteredVolumeUrl::url(QStringLiteral("3b4a97f8-a0c9-4110-9b9a-438b77cbab1a"));
        KFilePlacesModel places;
        QWidget parent;
        QMenu menu;
        ThisPc::addRegisteredVolumePins(menu, parent, places, url, QStringLiteral("Locked USB"), driveIcon);
        auto *pinAction = action(menu, QStringLiteral("pin"));
        auto *startAction = action(menu, QStringLiteral("start"));
        QVERIFY(pinAction && pinAction->isEnabled());
        QVERIFY(startAction && startAction->isEnabled());
        const auto bookmarks = [&] {
            QList<QModelIndex> result;
            for (int row = 0; row < places.rowCount(); ++row) {
                const auto index = places.index(row, 0);
                if (!places.isDevice(index) && places.url(index) == url) result.append(index);
            }
            return result;
        };
        pinAction->trigger();
        QTRY_COMPARE(bookmarks().size(), 1);
        QCOMPARE(places.text(bookmarks().first()), QStringLiteral("Locked USB"));
        pinAction->trigger();
        QTRY_COMPARE(bookmarks().size(), 1);
        linking.calls.clear();
        startAction->trigger();
        QTRY_COMPARE(linking.calls.size(), 2);
        const auto service = KService::serviceByStorageId(linking.calls.first().arguments().at(1).toString().mid(13));
        QVERIFY(service && service->isValid());
        KIO::DesktopExecParser parser(*service, {});
        QCOMPARE(parser.resultingArguments(), QStringList({QCoreApplication::applicationFilePath(), url.toString(QUrl::FullyEncoded)}));
        QVERIFY(!service->exec().contains(QStringLiteral("/dev/")));
        QMenu invalid;
        ThisPc::addRegisteredVolumePins(invalid, parent, places, QUrl::fromLocalFile(QStringLiteral("/")), QStringLiteral("Invalid"), driveIcon);
        QVERIFY(invalid.actions().isEmpty());
    }

    void preservesApplicationLauncher()
    {
        const QString desktopId = QStringLiteral("org.winix.menu-launch-test");
        const QString applications = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/applications");
        QVERIFY(QDir().mkpath(applications));
        KDesktopFile desktop(applications + QLatin1Char('/') + desktopId + QStringLiteral(".desktop"));
        auto group = desktop.desktopGroup();
        group.writeEntry("Type", "Application");
        group.writeEntry("Name", "Isolated application launcher");
        group.writeEntry("Exec", QStringLiteral("/bin/echo \"development profile\" %u"));
        QVERIFY(desktop.sync());
        QTRY_VERIFY(KService::serviceByDesktopName(desktopId));
        QGuiApplication::setDesktopFileName(desktopId);
        KFilePlacesModel places;
        QWidget parent;
        QMenu menu;
        const auto url = QUrl::fromLocalFile(QStringLiteral("/"));
        ThisPc::addDriveMenuActions(menu, parent, places, url, QStringLiteral("System"), driveIcon);
        linking.calls.clear();
        action(menu, QStringLiteral("start"))->trigger();
        QTRY_COMPARE(linking.calls.size(), 2);
        const auto pinned = KService::serviceByStorageId(linking.calls.first().arguments().at(1).toString().mid(13));
        QVERIFY(pinned);
        KService launcher(pinned->entryPath());
        KIO::DesktopExecParser parser(launcher, {});
        const auto arguments = parser.resultingArguments();
        QCOMPARE(arguments.size(), 3);
        QCOMPARE(arguments.at(0), QStringLiteral("/bin/echo"));
        QCOMPARE(arguments.at(1), QStringLiteral("development profile"));
        QCOMPARE(QUrl::fromUserInput(arguments.last(), {}, QUrl::AssumeLocalFile), url);
        QGuiApplication::setDesktopFileName({});
    }

    void virtualThisPcFavorite()
    {
        QWidget parent;
        QMenu menu;
        const auto url = QUrl(QStringLiteral("thispc:/"));
        auto *start = ThisPc::addThisPcStartAction(menu, parent, QStringLiteral("This PC"), driveIcon);
        QVERIFY(start && start->isEnabled());
        QCOMPARE(action(menu, QStringLiteral("start")), start);
        linking.calls.clear();
        start->trigger();
        QTRY_COMPARE(linking.calls.size(), 2);
        const auto arguments = linking.calls.first().arguments();
        QCOMPARE(arguments.first().toString(), QStringLiteral("org.kde.plasma.favorites.applications"));
        const auto resource = arguments.at(1).toString();
        QVERIFY(resource.startsWith(QStringLiteral("applications:")));
        const auto service = KService::serviceByStorageId(resource.mid(13));
        QVERIFY(service && service->isValid());
        QCOMPARE(service->name(), QStringLiteral("This PC"));
        QVERIFY(service->noDisplay());
        QCOMPARE(QImage(service->icon()).convertToFormat(QImage::Format_ARGB32),
                 driveIcon.pixmap(128, 128).toImage().convertToFormat(QImage::Format_ARGB32));
        KIO::DesktopExecParser parser(*service, {});
        QCOMPARE(parser.resultingArguments(), QStringList({QCoreApplication::applicationFilePath(), url.toString()}));
        linking.calls.clear();
        start->trigger();
        QTRY_COMPARE(linking.calls.size(), 2);
        QCOMPARE(linking.calls.first().arguments().at(1).toString(), resource);
        auto bus = QDBusConnection::sessionBus();
        QVERIFY(bus.unregisterService(QStringLiteral("org.kde.plasmashell")));
        QMenu unavailable;
        QVERIFY(!ThisPc::addThisPcStartAction(unavailable, parent, QStringLiteral("This PC"), driveIcon));
        QVERIFY(bus.registerService(QStringLiteral("org.kde.plasmashell")));
    }

    void networkFavoriteUsesProvidedArtworkAndRefreshesIt()
    {
        QWidget parent;
        const QUrl url(QStringLiteral("smb://alice:secret@example.test/share"));
        QMenu first;
        auto *start = ThisPc::addPinToStartAction(first, parent, url, QStringLiteral("Network share"), driveIcon);
        QVERIFY(start);
        linking.calls.clear();
        start->trigger();
        QTRY_COMPARE(linking.calls.size(), 2);
        const auto resource = linking.calls.first().arguments().at(1).toString();
        const auto service = KService::serviceByStorageId(resource.mid(13));
        QVERIFY(service);
        const auto firstIcon = service->icon();
        QCOMPARE(QImage(firstIcon).convertToFormat(QImage::Format_ARGB32),
                 driveIcon.pixmap(128, 128).toImage().convertToFormat(QImage::Format_ARGB32));
        KIO::DesktopExecParser parser(*service, {});
        QVERIFY(!parser.resultingArguments().join(QLatin1Char(' ')).contains(QStringLiteral("secret")));

        QPixmap changed(128, 128);
        changed.fill(Qt::green);
        const QIcon replacement(changed);
        QMenu second;
        start = ThisPc::addPinToStartAction(second, parent, url, QStringLiteral("Network share"), replacement);
        linking.calls.clear();
        start->trigger();
        QTRY_COMPARE(linking.calls.size(), 2);
        QCOMPARE(linking.calls.first().arguments().at(1).toString(), resource);
        const auto updated = KService::serviceByStorageId(resource.mid(13));
        QVERIFY(updated);
        QVERIFY(updated->icon() != firstIcon);
        QCOMPARE(QImage(updated->icon()).convertToFormat(QImage::Format_ARGB32),
                 replacement.pixmap(128, 128).toImage().convertToFormat(QImage::Format_ARGB32));
    }

    void foldersAndInvalidDrives()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        const QString path = folder.path() + QStringLiteral("/space % quote\" dollar$ backtick` عربية");
        QVERIFY(QDir().mkpath(path));
        const auto url = QUrl::fromLocalFile(path);
        KFilePlacesModel places;
        QWidget parent;
        QMenu menu;
        ThisPc::addFolderMenuActions(menu, parent, places, url, QStringLiteral("Folder"));
        QVERIFY(action(menu, QStringLiteral("start")));
        linking.calls.clear();
        action(menu, QStringLiteral("start"))->trigger();
        QTRY_COMPARE(linking.calls.size(), 1);
        QCOMPARE(linking.calls.first().arguments(), QList<QVariant>({QStringLiteral("org.kde.plasma.favorites.documents"), url.toString(), QStringLiteral(":current")}));
        QMenu drive;
        ThisPc::addDriveMenuActions(drive, parent, places, url, QStringLiteral("قرص (D: sdb1)"), driveIcon);
        linking.calls.clear();
        action(drive, QStringLiteral("start"))->trigger();
        QTRY_COMPARE(linking.calls.size(), 2);
        const auto service = KService::serviceByStorageId(linking.calls.first().arguments().at(1).toString().mid(13));
        QVERIFY(service && service->isValid());
        QCOMPARE(service->name(), QStringLiteral("قرص (D: sdb1)"));
        KIO::DesktopExecParser parser(*service, {});
        QCOMPARE(parser.resultingArguments(), QStringList({QCoreApplication::applicationFilePath(), url.toString(QUrl::FullyEncoded)}));
        QMenu invalid;
        ThisPc::addDriveMenuActions(invalid, parent, places, {}, {}, driveIcon);
        QVERIFY(invalid.actions().isEmpty());
    }

    void changesSystemLetterThroughDialog()
    {
        auto &letters = DriveLetters::instance();
        KFilePlacesModel places;
        letters.refresh(places);
        letters.update({});
        const auto system = letters.system().id;
        QCOMPARE(letters.letter(system), QLatin1Char('C'));
        QWidget parent;
        QStringList errors;
        for (const auto &selection : {QStringLiteral("Z:"), QStringLiteral("C:")}) {
            QMenu menu;
            auto *change = DriveLetterDialog::addAction(menu, parent, system, [&](const QString &error) { errors.append(error); });
            QVERIFY(change && change->isEnabled());
            QStringList choices;
            QString current;
            QTimer::singleShot(0, &parent, [&] {
                if (auto *dialog = parent.findChild<QInputDialog *>()) {
                    if (auto *combo = dialog->findChild<QComboBox *>()) {
                        for (int row = 0; row < combo->count(); ++row) {
                            choices.append(combo->itemText(row));
                        }
                        current = combo->currentText();
                    }
                    dialog->setTextValue(selection);
                    dialog->accept();
                }
            });
            change->trigger();
            QVERIFY(choices.contains(QStringLiteral("C:")));
            QVERIFY(choices.contains(QStringLiteral("Z:")));
            QVERIFY(!choices.contains(QStringLiteral("A:")) && !choices.contains(QStringLiteral("B:")));
            QCOMPARE(current, selection == QLatin1String("Z:") ? QStringLiteral("C:") : QStringLiteral("Z:"));
            QCOMPARE(letters.letter(system), selection.front());
            QCOMPARE(letters.letterOwner(selection.front()), system);
        }
        QVERIFY(errors.isEmpty());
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
    for (const auto *part : {"DATA", "CONFIG", "CACHE"}) {
        qunsetenv((QByteArray("WINIXEXPLORER_DESKTOP_") + part + "_HOME").constData());
    }
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("winixexplorer-menu-test"));
    MenuActionsTest test;
    return QTest::qExec(&test, argc, argv);
}
#include "thispcmenuactionstest.moc"
