// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <memory>

class KJob;
class QDBusPendingCallWatcher;
class QTemporaryFile;
namespace KIO {
class SimpleJob;
}

namespace WinixPreview {
class Session;

class RemotePreview final : public QObject {
    Q_OBJECT
public:
    explicit RemotePreview(Session &session);
    ~RemotePreview() override;
    static bool supports(const QUrl &url);
    void open(const QUrl &url, bool manual = false);
    void cancel();
    bool acquiring() const;
    bool canRetryWithDownload() const;

Q_SIGNALS:
    void status(const QString &message);
    void failed(const QString &message, bool offerDownload);

private:
    void download();
    void readOnDemand();
    void receive(const QByteArray &data);
    void handleRedirect(KIO::SimpleJob *job, const QUrl &target);
    void stopAcquiring();
    void fail(const QString &message, bool offerDownload = false);
    double estimatedSeconds(qint64 bytes) const;

    Session &m_session;
    QUrl m_url;
    QUrl m_server;
    QUrl m_recentServer;
    KJob *m_job = nullptr;
    QDBusPendingCallWatcher *m_mount = nullptr;
    std::unique_ptr<QTemporaryFile> m_file;
    QTimer m_total;
    QTimer m_idle;
    QElapsedTimer m_sample;
    QElapsedTimer m_recentSample;
    qint64 m_previewSizeLimit;
    qint64 m_size = -1;
    qint64 m_received = 0;
    qint64 m_sampleStart = 0;
    double m_recentRate = 0;
    bool m_manual = false;
    bool m_direct = false;
};
}
