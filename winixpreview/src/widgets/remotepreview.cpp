// SPDX-License-Identifier: GPL-3.0-or-later
#include "remotepreview.h"
#include "../inputlimits.h"
#include <winixpreview/session.h>
#include <winixpreview/settings.h>
#include <KIO/StatJob>
#include <KIO/TransferJob>
#include <KProtocolManager>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QTemporaryFile>
#include <cmath>
#include <sys/stat.h>
#include <utility>

namespace WinixPreview {
namespace {
constexpr qint64 UnmeasuredDownloadSize = 32 * MiB;
constexpr qint64 AutomaticDownloadLimit = 128 * MiB;
constexpr int AutomaticTimeMs = 30000;
constexpr int ManualTimeMs = 10 * 60 * 1000;
constexpr int IdleTimeMs = 8000;
constexpr double DownloadThresholdSeconds = 10;

bool supportsSeekableNetworkPreview(const QString &name)
{
    return name.endsWith(QLatin1String(".pdf"), Qt::CaseInsensitive)
        || name.endsWith(QLatin1String(".mp4"), Qt::CaseInsensitive);
}
}

RemotePreview::RemotePreview(Session &session)
    : m_session(session), m_previewSizeLimit(Settings::instance()->previewSizeLimit())
{
    m_total.setSingleShot(true);
    m_idle.setSingleShot(true);
    connect(&m_total, &QTimer::timeout, this, [this] {
        fail(tr("Preparing the network preview took too long."), !m_manual);
    });
    connect(&m_idle, &QTimer::timeout, this, [this] {
        fail(tr("The network share stopped responding."));
    });
}

RemotePreview::~RemotePreview()
{
    stopAcquiring();
}

bool RemotePreview::supports(const QUrl &url)
{
    return (url.scheme() == QLatin1String("smb") || url.scheme() == QLatin1String("sftp"))
        && url.isValid() && !url.host().isEmpty() && !url.fileName().isEmpty();
}

bool RemotePreview::acquiring() const
{
    return m_total.isActive();
}

bool RemotePreview::canRetryWithDownload() const
{
    return m_direct && m_size <= m_previewSizeLimit;
}

void RemotePreview::open(const QUrl &url, bool manual)
{
    cancel();
    m_url = url;
    m_server = url.adjusted(QUrl::RemovePath | QUrl::RemoveUserInfo | QUrl::RemoveQuery | QUrl::RemoveFragment);
    m_previewSizeLimit = Settings::instance()->previewSizeLimit();
    m_manual = manual;
    m_total.start(m_manual ? ManualTimeMs : AutomaticTimeMs);
    m_idle.start(IdleTimeMs);
    Q_EMIT status(tr("Checking the network file…"));
    auto job = KIO::stat(m_url, KIO::StatJob::SourceSide, KIO::StatBasic | KIO::StatResolveSymlink, KIO::HideProgressInfo);
    m_job = job;
    connect(job, &KIO::StatJob::redirection, this, [this, job](KIO::Job *, const QUrl &target) {
        handleRedirect(job, target);
    });
    connect(job, &KJob::result, this, [this, job] {
        m_job = nullptr;
        const auto &entry = job->statResult();
        if (job->error() || (entry.contains(KIO::UDSEntry::UDS_FILE_TYPE)
            && !S_ISREG(entry.numberValue(KIO::UDSEntry::UDS_FILE_TYPE)))) {
            fail(tr("The selected network file could not be accessed."));
            return;
        }
        m_size = entry.numberValue(KIO::UDSEntry::UDS_SIZE, -1);
        if (m_size > m_previewSizeLimit) {
            fail(previewSizeLimitError(m_previewSizeLimit));
            return;
        }
        const double estimate = estimatedSeconds(m_size);
        const bool preferDirect = m_size > AutomaticDownloadLimit || estimate > DownloadThresholdSeconds
            || (estimate < 0 && (m_size < 0 || m_size > UnmeasuredDownloadSize));
        if (m_manual || !preferDirect) {
            download();
        } else if (supportsSeekableNetworkPreview(m_url.fileName())) {
            readOnDemand();
        } else {
            fail(tr("This network file needs to be downloaded to show a preview."), true);
        }
    });
}

void RemotePreview::download()
{
    m_file = std::make_unique<QTemporaryFile>(QDir::temp().filePath(QStringLiteral("winixpreview-XXXXXX")));
    if (!m_file->open()) {
        fail(tr("A private temporary file could not be created."));
        return;
    }
    m_idle.start(IdleTimeMs);
    Q_EMIT status(tr("Downloading network preview…"));
    auto job = KIO::get(m_url, KIO::Reload, KIO::HideProgressInfo);
    m_job = job;
    connect(job, &KIO::TransferJob::redirection, this, [this, job](KIO::Job *, const QUrl &target) {
        handleRedirect(job, target);
    });
    connect(job, &KIO::TransferJob::data, this, [this](KIO::Job *, const QByteArray &data) { receive(data); });
    connect(job, &KJob::result, this, [this, job] {
        m_job = nullptr;
        if (job->error()) {
            fail(tr("The network file could not be downloaded."));
            return;
        }
        if ((m_size >= 0 && m_size != m_received) || !m_file->flush()) {
            fail(tr("The downloaded preview is incomplete or the network file changed."));
            return;
        }
        auto snapshot = std::move(m_file);
        stopAcquiring();
        Q_EMIT status(tr("Loading preview…"));
        m_session.openSnapshot(std::move(snapshot), m_url.fileName());
    });
}

void RemotePreview::receive(const QByteArray &data)
{
    if (data.isEmpty()) {
        return;
    }
    if (data.size() > m_previewSizeLimit - m_received) {
        fail(previewSizeLimitError(m_previewSizeLimit));
        return;
    }
    if (!m_manual && data.size() > AutomaticDownloadLimit - m_received) {
        if (supportsSeekableNetworkPreview(m_url.fileName())) {
            readOnDemand();
        } else {
            fail(tr("The automatic download exceeds its size limit."), true);
        }
        return;
    }
    if (m_file->write(data) != data.size()) {
        fail(tr("The temporary preview file could not be written."));
        return;
    }
    m_received += data.size();
    m_idle.start(IdleTimeMs);
    if (!m_sample.isValid()) {
        m_sample.start();
        m_sampleStart = m_received;
    }
    if (m_sample.elapsed() >= 750 && m_received > m_sampleStart) {
        m_recentRate = static_cast<double>(m_received - m_sampleStart) * 1000 / static_cast<double>(m_sample.elapsed());
        m_recentServer = m_server;
        m_recentSample.start();
        const double estimate = estimatedSeconds(m_size < 0 ? -1 : qMax<qint64>(0, m_size - m_received));
        if (!m_manual && estimate > DownloadThresholdSeconds) {
            if (supportsSeekableNetworkPreview(m_url.fileName())) {
                readOnDemand();
            } else {
                fail(tr("This network file needs more time to download."), true);
            }
            return;
        }
    }
    if (m_size > 0) {
        const auto percent = qMin<qint64>(100, m_received * 100 / m_size);
        const auto estimate = estimatedSeconds(qMax<qint64>(0, m_size - m_received));
        if (estimate >= 1 && estimate <= ManualTimeMs / 1000) {
            Q_EMIT status(tr("Downloading network preview… %1%, about %2 s left")
                .arg(percent).arg(static_cast<int>(std::ceil(estimate))));
        } else {
            Q_EMIT status(tr("Downloading network preview… %1%").arg(percent));
        }
    }
}

void RemotePreview::handleRedirect(KIO::SimpleJob *job, const QUrl &target)
{
    // KIO can resolve the cached SMB account by redirecting to a URL that
    // includes the username. Keep the selected scheme, host, port and file.
    if (!target.matches(m_url, QUrl::RemoveUserInfo) || m_received != 0) {
        job->setRedirectionHandlingEnabled(false);
        fail(tr("The network file was redirected to a different location."));
        return;
    }
    m_url = target.adjusted(QUrl::RemovePassword);
}

void RemotePreview::readOnDemand()
{
    if (!KProtocolManager::supportsOpening(m_url)) {
        fail(tr("Direct reading is unavailable for this network file."), true);
        return;
    }
    if (auto job = std::exchange(m_job, nullptr)) {
        job->disconnect(this);
        job->kill();
    }
    m_file.reset();
    m_direct = true;
    m_idle.stop();
    Q_EMIT status(tr("Opening the network preview…"));
    auto message = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KIOFuse"), QStringLiteral("/org/kde/KIOFuse"),
        QStringLiteral("org.kde.KIOFuse.VFS"), QStringLiteral("mountUrl"));
    message << m_url.toString(QUrl::FullyEncoded);
    m_mount = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message, IdleTimeMs), this);
    connect(m_mount, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *watcher) {
        const QDBusPendingReply<QString> reply = *watcher;
        watcher->deleteLater();
        m_mount = nullptr;
        if (!reply.isValid() || !QDir::isAbsolutePath(reply.value())) {
            fail(tr("Direct reading is unavailable for this network file."), true);
            return;
        }
        stopAcquiring();
        m_session.openNetworkPath(reply.value(), m_url.fileName());
    });
}

void RemotePreview::stopAcquiring()
{
    m_total.stop();
    m_idle.stop();
    if (auto job = std::exchange(m_job, nullptr)) {
        job->disconnect(this);
        job->kill();
    }
    if (auto watcher = std::exchange(m_mount, nullptr)) {
        watcher->disconnect(this);
        watcher->deleteLater();
    }
    m_file.reset();
}

void RemotePreview::cancel()
{
    stopAcquiring();
    m_url.clear();
    m_size = -1;
    m_received = 0;
    m_sample.invalidate();
    m_direct = false;
}

void RemotePreview::fail(const QString &message, bool offerDownload)
{
    stopAcquiring();
    Q_EMIT failed(message, offerDownload && m_size <= m_previewSizeLimit);
}

double RemotePreview::estimatedSeconds(qint64 bytes) const
{
    if (bytes < 0 || m_server != m_recentServer || !m_recentSample.isValid() || m_recentSample.elapsed() > 120000
        || m_recentRate <= 0) {
        return -1;
    }
    return static_cast<double>(bytes) / m_recentRate;
}
}
