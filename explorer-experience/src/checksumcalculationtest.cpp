// SPDX-License-Identifier: LGPL-2.0-or-later
#include "checksumcalculation.h"
#include <QFile>
#include <QTemporaryDir>
#include <QTest>
#include <QtConcurrentRun>
#ifdef Q_OS_UNIX
#include <sys/stat.h>
#endif

class ChecksumCalculationTest : public QObject
{
    Q_OBJECT
    QTemporaryDir directory;
    QByteArray digest(const QString &path)
    {
        auto future = QtConcurrent::run(ExplorerExperience::calculateChecksum, path, QCryptographicHash::Sha256);
        future.waitForFinished();
        return future.resultCount() ? future.result() : QByteArray();
    }
private Q_SLOTS:
    void regularAndEmptyFiles()
    {
        QVERIFY(directory.isValid());
        const QByteArray bytes("contents\0with binary data", 25);
        QFile file(directory.filePath(QStringLiteral("regular")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(bytes), bytes.size());
        file.close();
        QCOMPARE(digest(file.fileName()), QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.close();
        QCOMPARE(digest(file.fileName()), QCryptographicHash::hash({}, QCryptographicHash::Sha256).toHex());
    }
    void rejectsReplacedPaths()
    {
        const QString path = directory.filePath(QStringLiteral("replaced"));
        QVERIFY(QFile::link(directory.filePath(QStringLiteral("regular")), path));
        QVERIFY(digest(path).isEmpty());
        QVERIFY(QFile::remove(path));
#ifdef Q_OS_UNIX
        QCOMPARE(::mkfifo(QFile::encodeName(path).constData(), 0600), 0);
        QVERIFY(digest(path).isEmpty());
#endif
        QVERIFY(digest(directory.path()).isEmpty());
        QVERIFY(digest(directory.filePath(QStringLiteral("missing"))).isEmpty());
    }
    void cancellationBeforeOpening()
    {
        QPromise<QByteArray> promise;
        promise.start();
        auto future = promise.future();
        future.cancel();
        ExplorerExperience::calculateChecksum(promise, directory.path(), QCryptographicHash::Sha256);
        promise.finish();
        QCOMPARE(future.resultCount(), 0);
    }
};
QTEST_GUILESS_MAIN(ChecksumCalculationTest)
#include "checksumcalculationtest.moc"
