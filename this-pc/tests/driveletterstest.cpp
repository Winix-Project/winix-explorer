// SPDX-License-Identifier: GPL-2.0-or-later

#include "storage/driveletters.h"

#include <KConfig>
#include <KConfigGroup>

#include <QFile>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QTest>

class DriveLettersTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void keepsLettersWhenDevicesAreRenamed();
    void reservesFixedAndManualLetters();
    void migratesExistingAssignments();
    void movesSystemLetterAndReusesC();
    void swapsSystemLetter_data();
    void swapsSystemLetter();
    void skipsAmbiguousIdentities();
    void sharesLettersWithSavedNetworkLocations();
    void keepsTemporaryLettersForMountedShares();
    void changesTemporaryLettersWithoutPersistentReservations();
};

void DriveLettersTest::keepsLettersWhenDevicesAreRenamed()
{
    QTemporaryDir profile;
    QVERIFY(profile.isValid());
    const auto config = profile.filePath(QStringLiteral("drivelettersrc"));
    const QString home = QStringLiteral("home-volume");
    const QString local = QStringLiteral("system-data");
    const QString first = QStringLiteral("data-first");
    const QString second = QStringLiteral("data-second");
    const QString another = QStringLiteral("other-disk");
    {
        DriveLetters letters(config);
        letters.update({{second, QStringLiteral("sdb"), 2},
                        {another, QStringLiteral("sdc"), 1},
                        {first, QStringLiteral("sdb"), 1},
                        {home, QStringLiteral("sdd"), 1, true},
                        {local, QStringLiteral("sda"), 2, false, true}});
        QCOMPARE(letters.letter(letters.system().id), QLatin1Char('C'));
        QCOMPARE(letters.letter(home), QLatin1Char('D'));
        QCOMPARE(letters.letter(local), QLatin1Char('E'));
        QCOMPARE(letters.displayName(QStringLiteral("Data"), {first, QStringLiteral("/dev/sdb1")}), QStringLiteral("Data (F: sdb1)"));
        QCOMPARE(letters.letter(second), QLatin1Char('G'));
        QCOMPARE(letters.letter(another), QLatin1Char('H'));
    }

    DriveLetters letters(config);
    const QString added = QStringLiteral("data-third");
    letters.update({{first, QStringLiteral("sdf"), 1},
                    {second, QStringLiteral("sdf"), 2},
                    {added, QStringLiteral("sdf"), 3},
                    {another, QStringLiteral("sdb"), 1},
                    {local, QStringLiteral("sdc"), 2, false, true},
                    {home, QStringLiteral("sda"), 1, true}});
    QCOMPARE(letters.displayName(QStringLiteral("Data"), {first, QStringLiteral("/dev/sdf1")}), QStringLiteral("Data (F: sdf1)"));
    QCOMPARE(letters.letter(second), QLatin1Char('G'));
    QCOMPARE(letters.letter(another), QLatin1Char('H'));
    QCOMPARE(letters.letter(added), QLatin1Char('I'));

    letters.setDisplayOptions(false, true);
    QCOMPARE(letters.displayName(QStringLiteral("Data"), {first, QStringLiteral("/dev/sdf1")}), QStringLiteral("Data (sdf1)"));
    letters.setDisplayOptions(true, false);
    QCOMPARE(letters.displayName(QStringLiteral("Data"), {first, QStringLiteral("/dev/sdf1")}), QStringLiteral("Data (F:)"));
    letters.setDisplayOptions(false, false);
    QCOMPARE(letters.displayName(QStringLiteral("Data"), {first, QStringLiteral("/dev/sdf1")}), QStringLiteral("Data"));
    const DriveLetters reopened(config);
    QVERIFY(!reopened.showLetters());
    QVERIFY(!reopened.showDeviceNames());
}

void DriveLettersTest::reservesFixedAndManualLetters()
{
    QTemporaryDir profile;
    QVERIFY(profile.isValid());
    const auto config = profile.filePath(QStringLiteral("drivelettersrc"));
    const DriveLetters::Volume fixed{QStringLiteral("fixed"), QStringLiteral("sda"), 2, false, true};
    const DriveLetters::Volume first{QStringLiteral("first-usb"), QStringLiteral("sdb"), 1, false, false, true};
    const DriveLetters::Volume second{QStringLiteral("second-usb"), QStringLiteral("sdc"), 1, false, false, true};
    {
        DriveLetters letters(config);
        letters.update({fixed, first});
        QCOMPARE(letters.letter(fixed.id), QLatin1Char('D'));
        QCOMPARE(letters.letter(first.id), QLatin1Char('E'));
        letters.update({second});
        QCOMPARE(letters.letter(second.id), QLatin1Char('E'));
    }

    DriveLetters letters(config);
    letters.update({fixed, first, second});
    QCOMPARE(letters.letter(second.id), QLatin1Char('E'));
    QCOMPARE(letters.letter(first.id), QLatin1Char('F'));
    QVERIFY(!letters.changeLetter(first.id, QLatin1Char('E'), {}));
    QVERIFY(letters.changeLetter(first.id, QLatin1Char('E'), second.id));
    QCOMPARE(letters.letter(first.id), QLatin1Char('E'));
    QCOMPARE(letters.letter(second.id), QLatin1Char('F'));
    QVERIFY(!letters.changeLetter(first.id, QLatin1Char('C'), {}));

    DriveLetters reopened(config);
    const DriveLetters::Volume home{QStringLiteral("later-home"), QStringLiteral("sdd"), 1, true};
    reopened.update({fixed, second, home});
    QCOMPARE(reopened.letterOwner(QLatin1Char('E')), first.id);
    QCOMPARE(reopened.letter(second.id), QLatin1Char('F'));
    QCOMPARE(reopened.letter(home.id), QLatin1Char('G'));
}

void DriveLettersTest::migratesExistingAssignments()
{
    QTemporaryDir profile;
    QVERIFY(profile.isValid());
    const auto configPath = profile.filePath(QStringLiteral("drivelettersrc"));
    const DriveLetters::Volume disk{QStringLiteral("disk"), QStringLiteral("sda"), 2};
    const DriveLetters::Volume home{QStringLiteral("home-volume"), QStringLiteral("sda"), 3, true};
    {
        KConfig config(configPath, KConfig::SimpleConfig);
        config.group(QStringLiteral("Assignments")).writeEntry(disk.id, QStringLiteral("E!"));
        config.group(QStringLiteral("Assignments")).writeEntry(home.id, QStringLiteral("D!"));
        config.group(QStringLiteral("Display")).writeEntry("ShowDeviceNames", false);
        QVERIFY(config.sync());
    }
    DriveLetters letters(configPath);
    letters.update({disk, home});
    const auto system = letters.system().id;
    QCOMPARE(letters.letter(system), QLatin1Char('C'));
    QCOMPARE(letters.letterOwner(QLatin1Char('C')), system);
    QVERIFY(letters.canChangeLetter(system));
    QCOMPARE(letters.letter(home.id), QLatin1Char('D'));
    QCOMPARE(letters.letter(disk.id), QLatin1Char('E'));
    QVERIFY(!letters.showDeviceNames());
    const KConfig saved(configPath, KConfig::SimpleConfig);
    QCOMPARE(saved.group(QStringLiteral("Assignments")).readEntry(system, QString()), QStringLiteral("C!"));
}

void DriveLettersTest::movesSystemLetterAndReusesC()
{
    QTemporaryDir profile;
    QVERIFY(profile.isValid());
    const auto configPath = profile.filePath(QStringLiteral("drivelettersrc"));
    const DriveLetters::Volume disk{QStringLiteral("disk"), QStringLiteral("sda"), 2};
    const QString system = QStringLiteral("system");
    {
        DriveLetters letters(configPath);
        letters.update({disk});
        QVERIFY(!letters.changeLetter(system, QLatin1Char('A'), {}));
        QVERIFY(!letters.changeLetter(system, QLatin1Char('B'), {}));
        QVERIFY(!letters.changeLetter(system, QLatin1Char('D'), {}));
        QVERIFY(letters.changeLetter(system, QLatin1Char('Z'), {}));
        QCOMPARE(letters.letter(system), QLatin1Char('Z'));
        QVERIFY(letters.letterOwner(QLatin1Char('C')).isEmpty());
        QCOMPARE(letters.letter(disk.id), QLatin1Char('D'));
        QVERIFY(letters.changeLetter(disk.id, QLatin1Char('C'), {}));
        QCOMPARE(letters.letterOwner(QLatin1Char('C')), disk.id);
        QCOMPARE(letters.displayName({}, letters.system()), QStringLiteral("System (Z:)"));
        QVERIFY(!letters.changeLetter(system, QLatin1Char('C'), {}));
    }
    {
        DriveLetters reopened(configPath);
        reopened.update({disk});
        QCOMPARE(reopened.letter(system), QLatin1Char('Z'));
        QCOMPARE(reopened.letter(disk.id), QLatin1Char('C'));
        reopened.update({});
        QCOMPARE(reopened.letterOwner(QLatin1Char('C')), disk.id);
        QVERIFY(!reopened.changeLetter(system, QLatin1Char('C'), disk.id)); // Offline manual assignments stay reserved.
        reopened.update({disk});
        QVERIFY(reopened.changeLetter(system, QLatin1Char('C'), disk.id));
        QCOMPARE(reopened.letter(system), QLatin1Char('C'));
        QCOMPARE(reopened.letter(disk.id), QLatin1Char('Z'));
    }
    DriveLetters reopened(configPath);
    reopened.update({disk});
    QCOMPARE(reopened.letter(system), QLatin1Char('C'));
    QCOMPARE(reopened.letter(disk.id), QLatin1Char('Z'));
    const DriveLetters::Volume added{QStringLiteral("added"), QStringLiteral("sdb"), 1};
    QVERIFY(reopened.changeLetter(system, QLatin1Char('Y'), {}));
    reopened.update({disk, added});
    QCOMPARE(reopened.letter(added.id), QLatin1Char('C')); // A newly discovered disk can also reuse C automatically.
    QCOMPARE(reopened.letter(system), QLatin1Char('Y'));
}

void DriveLettersTest::swapsSystemLetter_data()
{
    QTest::addColumn<bool>("fromSystem");
    QTest::newRow("from-system") << true;
    QTest::newRow("from-other-disk") << false;
}

void DriveLettersTest::swapsSystemLetter()
{
    QFETCH(bool, fromSystem);
    QTemporaryDir profile;
    QVERIFY(profile.isValid());
    const auto configPath = profile.filePath(QStringLiteral("drivelettersrc"));
    const DriveLetters::Volume disk{QStringLiteral("disk"), QStringLiteral("sda"), 2};
    QString system;
    {
        DriveLetters letters(configPath);
        letters.update({disk});
        system = letters.system().id;
        QVERIFY(fromSystem ? letters.changeLetter(system, QLatin1Char('D'), disk.id)
                           : letters.changeLetter(disk.id, QLatin1Char('C'), system));
        QCOMPARE(letters.letter(system), QLatin1Char('D'));
        QCOMPARE(letters.letter(disk.id), QLatin1Char('C'));
        QCOMPARE(letters.letterOwner(QLatin1Char('D')), system);
        QCOMPARE(letters.letterOwner(QLatin1Char('C')), disk.id);
    }
    DriveLetters reopened(configPath);
    reopened.update({disk});
    QCOMPARE(reopened.letter(system), QLatin1Char('D'));
    QCOMPARE(reopened.letter(disk.id), QLatin1Char('C'));
}

void DriveLettersTest::skipsAmbiguousIdentities()
{
    QTemporaryDir profile;
    QVERIFY(profile.isValid());
    DriveLetters letters(profile.filePath(QStringLiteral("drivelettersrc")));
    const DriveLetters::Volume original{QStringLiteral("same-id"), QStringLiteral("sda"), 1};
    const DriveLetters::Volume clone{original.id, QStringLiteral("sdb"), 1};
    letters.update({original, clone});
    QVERIFY(letters.letter(original.id).isNull());
    letters.update({original});
    QCOMPARE(letters.letter(original.id), QLatin1Char('D'));
    letters.update({original, clone});
    QVERIFY(letters.letter(original.id).isNull());
    letters.update({original});
    QCOMPARE(letters.letter(original.id), QLatin1Char('D'));
}

void DriveLettersTest::sharesLettersWithSavedNetworkLocations()
{
    QTemporaryDir profile;
    QVERIFY(profile.isValid());
    const auto config = profile.filePath(QStringLiteral("drivelettersrc"));
    const DriveLetters::Volume fixed{QStringLiteral("fixed"), QStringLiteral("sda"), 2, false, true};
    const DriveLetters::Volume removable{QStringLiteral("usb"), QStringLiteral("sdb"), 1, false, false, true};
    const DriveLetters::Volume location{QStringLiteral("network:share"), {}};
    {
        DriveLetters letters(config);
        letters.update({location, fixed, removable});
        QCOMPARE(letters.letter(fixed.id), QLatin1Char('D'));
        QCOMPARE(letters.letter(removable.id), QLatin1Char('E'));
        QCOMPARE(letters.displayName(QStringLiteral("Shared files"), {location.id, {}}), QStringLiteral("Shared files (F:)"));

        QVERIFY(letters.changeLetter(removable.id, QLatin1Char('F'), location.id));
        QCOMPARE(letters.letter(location.id), QLatin1Char('E'));
        QVERIFY(letters.changeLetter(location.id, QLatin1Char('Z'), {}));
    }

    DriveLetters reopened(config);
    reopened.update({location, removable, fixed});
    QCOMPARE(reopened.letter(location.id), QLatin1Char('Z'));
    QCOMPARE(reopened.letter(removable.id), QLatin1Char('F'));
    reopened.update({fixed, removable});
    QVERIFY(reopened.letterOwner(QLatin1Char('E')).isEmpty());
    QVERIFY(reopened.letterOwner(QLatin1Char('Z')).isEmpty());
}

void DriveLettersTest::keepsTemporaryLettersForMountedShares()
{
    QTemporaryDir profile;
    QTemporaryDir runtime;
    QVERIFY(profile.isValid());
    QVERIFY(runtime.isValid());
    const auto previousRuntime = qgetenv("XDG_RUNTIME_DIR");
    const auto restoreRuntime = qScopeGuard([&] {
        if (previousRuntime.isNull()) {
            qunsetenv("XDG_RUNTIME_DIR");
        } else {
            qputenv("XDG_RUNTIME_DIR", previousRuntime);
        }
    });
    qputenv("XDG_RUNTIME_DIR", QFile::encodeName(runtime.path()));

    const auto configPath = profile.filePath(QStringLiteral("drivelettersrc"));
    const DriveLetters::Volume disk{QStringLiteral("disk"), QStringLiteral("sda"), 1};
    const DriveLetters::Volume removable{QStringLiteral("removable"), QStringLiteral("sdb"), 1, false, false, true};
    const DriveLetters::Volume shortcut{QStringLiteral("network:saved"), {}};
    const auto first = QStringLiteral("mount:z");
    const auto second = QStringLiteral("mount:a");
    {
        DriveLetters letters(configPath);
        letters.update({disk, removable, shortcut});
        QCOMPARE(letters.letter(disk.id), QLatin1Char('D'));
        QCOMPARE(letters.letter(removable.id), QLatin1Char('E'));
        QCOMPARE(letters.letter(shortcut.id), QLatin1Char('F'));

        letters.update({disk, shortcut}, {first});
        QCOMPARE(letters.letter(first), QLatin1Char('G')); // Offline removable keeps E available.
        letters.update({disk, removable, shortcut}, {second, first});
        QCOMPARE(letters.letter(first), QLatin1Char('G'));
        QCOMPARE(letters.letter(second), QLatin1Char('H'));
        QCOMPARE(letters.letterOwner(QLatin1Char('G')), first);
        QVERIFY(letters.canChangeLetter(first));
        QVERIFY(!letters.changeLetter(disk.id, QLatin1Char('G'), first));

        const DriveLetters::Label mountLabel{first, {}};
        const auto name = QStringLiteral("Mounted share");
        QCOMPARE(letters.displayName(name, mountLabel), QStringLiteral("Mounted share (G:)"));
        letters.setDisplayOptions(false, true);
        QCOMPARE(letters.displayName(name, mountLabel), name);
        QCOMPARE(letters.letter(first), QLatin1Char('G'));
        letters.setDisplayOptions(true, true);
        QCOMPARE(letters.displayName(name, mountLabel), QStringLiteral("Mounted share (G:)"));

        const KConfig config(configPath, KConfig::SimpleConfig);
        const auto saved = config.group(QStringLiteral("Assignments"));
        QVERIFY(!saved.hasKey(first));
        QVERIFY(!saved.hasKey(second));
        QCOMPARE(config.group(QStringLiteral("Last Owners")).readEntry("G", QString()), QString());
    }

#ifdef Q_OS_LINUX
    DriveLetters reopened(configPath);
    reopened.update({disk, removable, shortcut}, {second, first});
    QCOMPARE(reopened.letter(first), QLatin1Char('G'));
    QCOMPARE(reopened.letter(second), QLatin1Char('H'));
    reopened.update({disk, removable, shortcut}, {second});
    QVERIFY(reopened.letter(first).isNull());
    QVERIFY(reopened.letterOwner(QLatin1Char('G')).isEmpty());
    const auto third = QStringLiteral("mount:new");
    reopened.update({disk, removable, shortcut}, {second, third});
    QCOMPARE(reopened.letter(third), QLatin1Char('G'));
    QCOMPARE(reopened.letter(second), QLatin1Char('H'));
    reopened.update({disk, removable}, {second, third, first});
    QCOMPARE(reopened.letter(first), QLatin1Char('F')); // A deleted shortcut releases its letter.
    QCOMPARE(reopened.letter(second), QLatin1Char('H'));

    const auto system = reopened.system().id;
    QVERIFY(reopened.changeLetter(system, QLatin1Char('Z'), {}));
    const auto extra = QStringLiteral("mount:reuse-c");
    reopened.update({disk, removable}, {second, third, first, extra});
    QCOMPARE(reopened.letter(extra), QLatin1Char('C'));
    QCOMPARE(reopened.letter(system), QLatin1Char('Z'));
    QVERIFY(!reopened.changeLetter(system, QLatin1Char('C'), extra));
    DriveLetters another(configPath);
    another.update({disk, removable}, {second, third, first, extra});
    QCOMPARE(another.letter(extra), QLatin1Char('C'));
    QCOMPARE(another.letter(system), QLatin1Char('Z'));
    another.update({disk, removable}, {second, third, first});
    QVERIFY(another.letterOwner(QLatin1Char('C')).isEmpty());
    QVERIFY(another.changeLetter(system, QLatin1Char('C'), {}));
#endif
}

void DriveLettersTest::changesTemporaryLettersWithoutPersistentReservations()
{
    QTemporaryDir profile;
    const auto configPath = profile.filePath(QStringLiteral("drivelettersrc"));
    const DriveLetters::Volume disk{QStringLiteral("disk"), {}, 0};
    const QString first = QStringLiteral("mount:editable-first");
    const QString second = QStringLiteral("mount:editable-second");
    DriveLetters letters(configPath);
    letters.update({disk}, {first, second});
    const auto firstLetter = letters.letter(first);
    const auto secondLetter = letters.letter(second);
    QVERIFY(letters.canChangeLetter(first));
    QVERIFY(!letters.canUseLetter(first, letters.letter(disk.id)));
    QVERIFY(letters.changeLetter(first, QLatin1Char('Z'), {}));
    DriveLetters reopened(configPath);
    reopened.update({disk}, {first, second});
    QCOMPARE(reopened.letter(first), QLatin1Char('Z'));
    QVERIFY(reopened.changeLetter(first, secondLetter, second));
    QCOMPARE(reopened.letter(first), secondLetter);
    QCOMPARE(reopened.letter(second), QLatin1Char('Z'));
    QVERIFY(!letters.changeLetter(first, firstLetter, {})); // Another window changed runtime assignments.
    const KConfig config(configPath, KConfig::SimpleConfig);
    QVERIFY(!config.group(QStringLiteral("Assignments")).hasKey(first));
    reopened.update({disk}, {});
    QVERIFY(reopened.letter(first).isNull());
    QVERIFY(reopened.letterOwner(QLatin1Char('Z')).isEmpty());
}

QTEST_MAIN(DriveLettersTest)
#include "driveletterstest.moc"
