// SPDX-License-Identifier: GPL-2.0-or-later

#include "views/thispcmodel.h"

#include <QPersistentModelIndex>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace ThisPc;

class ThisPcModelTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void preservesIdentityAndCapacity();
    void treatsLabelsAsText();
    void preservesSystemNavigationAfterLetterChanges();
    void contentLocationsOmitPasswords();
};

void ThisPcModelTest::preservesIdentityAndCapacity()
{
    QTemporaryDir profile;
    QVERIFY(profile.isValid());
    DriveLetters letters(profile.filePath(QStringLiteral("drivelettersrc")));
    Model model(QFont{});
    const auto section = model.section(Network);
    const Entry first{EntryKind::NetworkDrive, QStringLiteral("first"), QStringLiteral("A"), {}, QUrl::fromLocalFile(QStringLiteral("/mnt/a")), {}, {}};
    Entry second{EntryKind::NetworkDrive, QStringLiteral("second"), QStringLiteral("B"), {}, QUrl::fromLocalFile(QStringLiteral("/mnt/b")), {}, {}};
    model.setEntries(Network, {first, second}, letters);
    const QPersistentModelIndex selected(model.index(1, NameColumn, section));
    model.setSpace(selected, 100, 25);
    QSignalSpy resets(&model, &QAbstractItemModel::modelReset);

    model.setSortOrder(Qt::DescendingOrder);
    QVERIFY(selected.isValid());
    QCOMPARE(selected.row(), 0);
    QCOMPARE(selected.data(IdRole).toString(), second.id);
    QCOMPARE(selected.data(UsageRole).toDouble(), 0.75);

    second.name = QStringLiteral("Renamed");
    model.setEntries(Network, {second}, letters);
    QVERIFY(selected.isValid());
    QCOMPARE(selected.data(Qt::DisplayRole).toString(), second.name);
    QCOMPARE(selected.data(UsageRole).toDouble(), 0.75);

    second.url.clear();
    second.status = QStringLiteral("Disconnected");
    model.setEntries(Network, {second}, letters);
    QVERIFY(selected.isValid());
    QCOMPARE(selected.data(StatusTextRole).toString(), second.status);
    QVERIFY(!selected.data(UsageRole).isValid());
    QVERIFY(!QModelIndex(selected).siblingAtColumn(TotalColumn).data().isValid());

    model.setEntries(Network, {}, letters);
    QVERIFY(!selected.isValid());
    QCOMPARE(resets.size(), 0);
}

void ThisPcModelTest::treatsLabelsAsText()
{
    QTemporaryDir profile;
    QVERIFY(profile.isValid());
    DriveLetters letters(profile.filePath(QStringLiteral("drivelettersrc")));
    Model model(QFont{});
    const Entry entry{EntryKind::Folder, QStringLiteral("folder"), QStringLiteral("<b>Label & name</b>"), {},
                      QUrl::fromLocalFile(QStringLiteral("/tmp/folder")), {}, {}};
    model.setEntries(Folders, {entry}, letters);
    const auto index = model.index(0, NameColumn, model.section(Folders));
    QCOMPARE(index.data(Qt::DisplayRole).toString(), entry.name);
    QVERIFY(index.data(Qt::ToolTipRole).toString().contains(QStringLiteral("&lt;b&gt;Label &amp; name&lt;/b&gt;")));
}

void ThisPcModelTest::preservesSystemNavigationAfterLetterChanges()
{
    QTemporaryDir profile;
    QVERIFY(profile.isValid());
    DriveLetters letters(profile.filePath(QStringLiteral("drivelettersrc")));
    const DriveLetters::Volume disk{QStringLiteral("disk"), QStringLiteral("sda"), 2};
    letters.update({disk});
    letters.setDisplayOptions(true, false);
    const Entry system{EntryKind::System, QStringLiteral("/"), QStringLiteral("System"), {},
                       QUrl::fromLocalFile(QStringLiteral("/")), {}, {}, false, letters.system()};
    const Entry data{EntryKind::Device, disk.id, QStringLiteral("Data"), {}, QUrl::fromLocalFile(QStringLiteral("/mnt/data")),
                     {}, {}, false, {disk.id, {}}};
    Model model(QFont{});
    model.setEntries(Drives, {system, data}, letters);
    const QPersistentModelIndex selected(model.index(0, NameColumn, model.section(Drives)));
    QCOMPARE(selected.data(IdRole).toString(), system.id);
    model.setSpace(selected, 100, 25);
    QSignalSpy resets(&model, &QAbstractItemModel::modelReset);

    QVERIFY(letters.changeLetter(system.driveLabel.id, QLatin1Char('Z'), {}));
    QVERIFY(letters.changeLetter(disk.id, QLatin1Char('C'), {}));
    model.setEntries(Drives, {system, data}, letters);
    QVERIFY(selected.isValid());
    QCOMPARE(selected.data(Qt::DisplayRole).toString(), QStringLiteral("System (Z:)"));
    QCOMPARE(selected.data(IdRole).toString(), QStringLiteral("/"));
    QCOMPARE(selected.data(UrlRole).toUrl(), QUrl::fromLocalFile(QStringLiteral("/")));
    QCOMPARE(selected.data(DriveLetterIdRole).toString(), system.driveLabel.id);
    QCOMPARE(selected.data(UsageRole).toDouble(), 0.75);
    QCOMPARE(model.index(0, NameColumn, model.section(Drives)).data().toString(), QStringLiteral("Data (C:)"));
    QCOMPARE(resets.size(), 0);
}

void ThisPcModelTest::contentLocationsOmitPasswords()
{
    QTemporaryDir profile;
    DriveLetters letters(profile.filePath(QStringLiteral("drivelettersrc")));
    Model model(QFont{});
    Entry entry{EntryKind::NetworkDrive, QStringLiteral("remote"), QStringLiteral("Share"), {},
                QUrl::fromLocalFile(QStringLiteral("/mnt/share with spaces")), QStringLiteral("Connected"), {}};
    entry.networkSource = QStringLiteral("smb://alice:secret@server/share\n/mnt/share with spaces");
    model.setEntries(Network, {entry}, letters);
    const auto index = model.index(0, NameColumn, model.section(Network));
    QCOMPARE(index.data(LocationTextRole).toString(), QStringLiteral("smb://alice@server/share · /mnt/share with spaces"));
    model.setSpace(index, 100, 25);
    QCOMPARE(index.data(LocationTextRole).toString(), QStringLiteral("smb://alice@server/share · /mnt/share with spaces"));
    entry.networkSource.clear();
    entry.url = QUrl(QStringLiteral("smb://alice:secret@server/other"));
    model.setEntries(Network, {entry}, letters);
    QCOMPARE(index.data(LocationTextRole).toString(), QStringLiteral("smb://alice@server/other"));
}

QTEST_MAIN(ThisPcModelTest)
#include "thispcmodeltest.moc"
