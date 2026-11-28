// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <KIO/CopyJob>
#include <KIO/JobTracker>
#include <KIO/RestoreJob>
#include <KJobTrackerInterface>

#include <QElapsedTimer>
#include <QTest>

#include <algorithm>
#include <utility>

// Observe the real menu operation without replacing its progress UI or callback.
// A source disappearing (or a restored file appearing) can precede KJob::result.
class MenuOperation : public KJobTrackerInterface
{
public:
    enum class Kind { Trash, Restore };

    MenuOperation(Kind kind, QList<QUrl> urls)
        : m_previous(KIO::getJobTracker())
        , m_kind(kind)
        , m_urls(std::move(urls))
    {
        std::sort(m_urls.begin(), m_urls.end());
        m_elapsed.start();
        KIO::setJobTracker(this);
    }

    ~MenuOperation() override
    {
        KIO::setJobTracker(m_previous);
    }

    void registerJob(KJob *job) override
    {
        QList<QUrl> urls;
        if (m_kind == Kind::Trash) {
            if (const auto *copy = qobject_cast<KIO::CopyJob *>(job); copy && copy->destUrl().scheme() == QLatin1String("trash")) {
                urls = copy->srcUrls();
            }
        } else if (qobject_cast<KIO::RestoreJob *>(job)) {
            // KIO 6.13 declares trashUrls() without exporting an implementation.
            // This scope surrounds exactly one menu activation and waits for it
            // before any subsequent Restore command can be issued.
            urls = m_urls;
        }
        std::sort(urls.begin(), urls.end());
        if (!m_started && urls == m_urls && !urls.isEmpty()) {
            m_started = true;
            connect(job, &KJob::result, this, [this](KJob *finished) {
                m_finished = true;
                m_error = finished->error();
                if (m_error) {
                    m_errorText = finished->errorString();
                }
            });
        }
        m_previous->registerJob(job);
    }

    bool wait(const QString &scenario)
    {
        const bool completed = QTest::qWaitFor([this] { return m_finished; }, 15000);
        qInfo().noquote() << scenario << "native job: started=" << m_started << "completed=" << completed
                          << "error=" << m_error << "elapsed(ms)=" << m_elapsed.elapsed() << m_errorText;
        return m_started && completed && m_error == 0;
    }

private:
    KJobTrackerInterface *const m_previous;
    const Kind m_kind;
    QList<QUrl> m_urls;
    QElapsedTimer m_elapsed;
    bool m_started = false;
    bool m_finished = false;
    int m_error = 0;
    QString m_errorText;
};
