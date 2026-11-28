// SPDX-License-Identifier: GPL-2.0-or-later

#include "storage/networkmounts.h"
#include "storage/tcryptrequest.h"

#include <QBuffer>
#include <QTemporaryFile>
#include <QTest>

class NetworkMountsTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void recognizesEscapedAndCoveredMounts();
    void mergesGeneratedUnitsWithCurrentFstab();
    void acceptsOnlyDirectBlockAliases();
    void networkAddressRoundTrips();
};

void NetworkMountsTest::recognizesEscapedAndCoveredMounts()
{
    QBuffer input;
    input.setData("invalid line\n"
                  "31 10 0:21 / /mnt/test\\040share rw - cifs //server/share/ rw\n"
                  "32 10 0:22 / /mnt/hidden rw - fuse sshfs#user@host:/ rw\n"
                  "33 10 8:4 / /mnt/hidden rw - ext4 /dev/sda4 rw\n"
                  "34 10 0:23 / /mnt/sshfs rw - fuse.sshfs user@host:/ rw\n");
    QVERIFY(input.open(QIODevice::ReadOnly));
    const auto table = NetworkMounts::readMountTable(input);
    QCOMPARE(table.network.size(), 2);
    QCOMPARE(table.network.value(QStringLiteral("/mnt/test share")).source, QStringLiteral("//server/share"));
    QCOMPARE(table.network.value(QStringLiteral("/mnt/sshfs")).source, QStringLiteral("user@host:/"));
    QCOMPARE(table.types.value(QStringLiteral("/mnt/hidden")), QStringLiteral("ext4"));
}

void NetworkMountsTest::mergesGeneratedUnitsWithCurrentFstab()
{
    QTemporaryFile fragment;
    QVERIFY(fragment.open());
    const QByteArray output = "Id=mnt-fixture.mount\nLoadState=loaded\nType=cifs\n"
                              "Where=/mnt/fixture\nWhat=//server/fixture/\nSourcePath=/etc/fstab\n"
                              "LazyUnmount=yes\nFragmentPath=" + fragment.fileName().toUtf8() + '\n';
    const auto units = NetworkMounts::systemdMountUnits("mnt-fixture.mount generated\nfoo.service static\n");
    QCOMPARE(units, QStringList{QStringLiteral("mnt-fixture.mount")});
    const auto systemd = NetworkMounts::readSystemdMounts(output);
    QCOMPARE(systemd.size(), 1);
    const auto generated = systemd.constFirst();
    QCOMPARE(generated.source, QStringLiteral("//server/fixture"));
    QVERIFY(generated.unsafeUnitUnmount);
    QVERIFY(NetworkMounts::mergeDefinitions({}, systemd).isEmpty());

    auto fstab = generated;
    fstab.unit.clear();
    fstab.unsafeUnitUnmount = false;
    QCOMPARE(NetworkMounts::mergeDefinitions({fstab}, systemd).constFirst().unit, generated.unit);
    fstab.userMount = true;
    QVERIFY(NetworkMounts::mergeDefinitions({fstab}, systemd).constFirst().unit.isEmpty());
    fstab.userMount = false;
    fstab.id = QStringLiteral("different");
    QVERIFY(NetworkMounts::mergeDefinitions({fstab}, systemd).constFirst().unit.isEmpty());
}

void NetworkMountsTest::acceptsOnlyDirectBlockAliases()
{
    QCOMPARE(TcryptRequest::blockAliasDirectory(u"/dev/disk/by-id/sample-part1"), QStringView(u"/dev/disk/by-id"));
    QCOMPARE(TcryptRequest::blockAliasDirectory(u"/dev/disk/by-partuuid/sample"), QStringView(u"/dev/disk/by-partuuid"));
    QVERIFY(TcryptRequest::blockAliasDirectory(u"/dev/disk/by-id/").isEmpty());
    QVERIFY(TcryptRequest::blockAliasDirectory(u"/dev/disk/by-id/sample/child").isEmpty());
    QVERIFY(TcryptRequest::blockAliasDirectory(u"/dev/disk/by-id/..").isEmpty());
    QVERIFY(TcryptRequest::blockAliasDirectory(u"/dev/sda1").isEmpty());
}

void NetworkMountsTest::networkAddressRoundTrips()
{
    NetworkLocations::Drive drive;
    drive.type = QStringLiteral("cifs");
    drive.source = QStringLiteral("//server/share with space/عربية");
    QCOMPARE(NetworkMounts::source(drive, NetworkMounts::address(drive)), drive.source);
    QVERIFY(NetworkMounts::source(drive, QUrl(QStringLiteral("smb://user:secret@server/share"))).isEmpty());
    QVERIFY(NetworkMounts::source(drive, QUrl(QStringLiteral("smb://server:123/share"))).isEmpty());
    QVERIFY(NetworkMounts::source(drive, QUrl(QStringLiteral("file:///etc"))).isEmpty());
    drive.type = QStringLiteral("fuse.sshfs");
    drive.source = QStringLiteral("alice@[::1]:/share with space/عربية");
    const auto url = NetworkMounts::address(drive);
    QCOMPARE(url.host(), QStringLiteral("::1"));
    QCOMPARE(url.userName(), QStringLiteral("alice"));
    QCOMPARE(NetworkMounts::source(drive, url), drive.source);
    QVERIFY(NetworkMounts::source(drive, QUrl(QStringLiteral("smb://server/share"))).isEmpty());
}

QTEST_GUILESS_MAIN(NetworkMountsTest)
#include "networkmountstest.moc"
