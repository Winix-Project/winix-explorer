// SPDX-License-Identifier: GPL-2.0-or-later

#include <KIO/ListJob>
#include <KIO/WorkerBase>
#include <KLocalizedString>

#include <QCoreApplication>
#include <QEventLoop>
#include <QPointer>
#include <QSet>
#include <QTimer>
#include <QUrlQuery>

#include <array>
#include <sys/stat.h>

class CombinedSearchPlugin final : public QObject
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.kde.kio.worker.winixexplorersearch" FILE "combinedsearch.json")
};

class CombinedSearchWorker final : public QObject, public KIO::WorkerBase
{
public:
    CombinedSearchWorker(const QByteArray &pool, const QByteArray &app)
        : WorkerBase("winixexplorersearch", pool, app)
    {
    }

    KIO::WorkerResult stat(const QUrl &url) override
    {
        auto entry = rootEntry();
        const QString title = QUrlQuery(url).queryItemValue(QStringLiteral("title"), QUrl::FullyDecoded);
        entry.replace(KIO::UDSEntry::UDS_NAME, title);
        entry.replace(KIO::UDSEntry::UDS_DISPLAY_NAME, title);
        entry.replace(KIO::UDSEntry::UDS_URL, url.toString());
        statEntry(entry);
        return KIO::WorkerResult::pass();
    }

    KIO::WorkerResult listDir(const QUrl &url) override
    {
        const QUrlQuery query(url);
        const std::array<QUrl, 2> sources{
            QUrl(query.queryItemValue(QStringLiteral("filename"), QUrl::FullyDecoded)),
            QUrl(query.queryItemValue(QStringLiteral("content"), QUrl::FullyDecoded)),
        };
        // Only compose the native search protocols, never arbitrary/nested jobs.
        for (const auto &source : sources) {
            if (!source.isValid() || (source.scheme() != QLatin1String("filenamesearch") && source.scheme() != QLatin1String("baloosearch"))) {
                return KIO::WorkerResult::fail(KIO::ERR_MALFORMED_URL, url.toDisplayString());
            }
        }

        listEntry(rootEntry());
        QEventLoop loop;
        QSet<QUrl> seen;
        std::array<QPointer<KIO::ListJob>, 2> jobs;
        int remaining = sources.size();
        int errorCode = 0;
        QString errorText;
        const auto stopJobs = [&] {
            for (const auto &job : jobs) {
                if (job) {
                    job->kill();
                }
            }
        };
        for (size_t index = 0; index < sources.size(); ++index) {
            auto *job = KIO::listDir(sources[index], KIO::HideProgressInfo);
            jobs[index] = job;
            connect(job, &KIO::ListJob::entries, &loop, [&](KJob *, const KIO::UDSEntryList &entries) {
                for (const auto &entry : entries) {
                    const QString name = entry.stringValue(KIO::UDSEntry::UDS_NAME);
                    if (name == QLatin1String(".") || name == QLatin1String("..")) {
                        continue;
                    }
                    const QUrl itemUrl(entry.stringValue(KIO::UDSEntry::UDS_URL));
                    const QUrl key = itemUrl.adjusted(QUrl::NormalizePathSegments | QUrl::StripTrailingSlash);
                    if (!key.isEmpty() && !seen.contains(key)) {
                        seen.insert(key);
                        listEntry(entry); // Preserve native URLs and metadata for file operations.
                    }
                }
            });
            connect(job, &KJob::result, &loop, [&, index](KJob *finished) {
                jobs[index].clear();
                if (finished->error()) {
                    errorCode = finished->error();
                    errorText = finished->errorText();
                    stopJobs();
                    loop.quit();
                } else if (--remaining == 0) {
                    loop.quit();
                }
            });
        }
        QTimer cancelTimer;
        connect(&cancelTimer, &QTimer::timeout, &loop, [&] {
            if (wasKilled()) {
                errorCode = KIO::ERR_USER_CANCELED;
                stopJobs();
                loop.quit();
            }
        });
        cancelTimer.start(50);
        loop.exec();
        cancelTimer.stop();
        return errorCode ? KIO::WorkerResult::fail(errorCode, errorText) : KIO::WorkerResult::pass();
    }

private:
    static KIO::UDSEntry rootEntry()
    {
        KIO::UDSEntry entry;
        entry.fastInsert(KIO::UDSEntry::UDS_NAME, QStringLiteral("."));
        entry.fastInsert(KIO::UDSEntry::UDS_FILE_TYPE, S_IFDIR);
        entry.fastInsert(KIO::UDSEntry::UDS_MIME_TYPE, QStringLiteral("inode/directory"));
        entry.fastInsert(KIO::UDSEntry::UDS_ACCESS, 0700);
        entry.fastInsert(KIO::UDSEntry::UDS_DISPLAY_TYPE, i18n("Search Folder"));
        return entry;
    }
};

extern "C" Q_DECL_EXPORT int kdemain(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if (argc != 4) {
        return -1;
    }
    CombinedSearchWorker worker(argv[2], argv[3]);
    worker.dispatchLoop();
    return 0;
}

#include "combinedsearchworker.moc"
