// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <winixpreview/protocol.h>
#include <winixpreview/options.h>
#include <QObject>
#include <QProcess>
#include <QQueue>
#include <QTimer>
#include <QUrl>
#include <memory>

class QTemporaryFile;

namespace WinixPreview {
class Session : public QObject {
    Q_OBJECT
public:
    explicit Session(QObject *parent = nullptr);
    ~Session() override;
    void setWorkerExecutable(const QString &path);
    void setVideoThumbnailPolicy(const VideoThumbnailPolicy &policy);
    void open(const QUrl &url);
    void open(const QUrl &url, const PreviewOptions &options);
    // Host adapters supply a seekable path exposed by the desktop's network filesystem.
    void openNetworkPath(const QString &path, const QString &name);
    // Takes ownership of a completed temporary file while Bubblewrap pins it.
    void openSnapshot(std::unique_ptr<QTemporaryFile> snapshot, const QString &name);
    void queryCapabilities();
    void request(QJsonObject request);
    void cancel();
Q_SIGNALS:
    void ready(const QJsonObject &metadata);
    void capabilities(const QJsonObject &metadata);
    void reply(const QJsonObject &header, const QByteArray &payload);
    void failed(const QString &message);
private:
    void openPath(const QString &path, const QString &name, bool networkPath);
    void startWorker(qint64 inputSizeLimit);
    void readWorkerOutput(QProcess *process, qint64 inputSizeLimit);
    void handleWorkerHello(const QJsonObject &header, qint64 inputSizeLimit);
    void dispatchWorkerReply(const Message &message);
    void sendNext();
    void fail(const QString &message);
    QString workerExecutable() const;
    QString m_workerPath;
    PreviewOptions m_options;
    VideoThumbnailPolicy m_thumbnailPolicy;
    QProcess *m_process = nullptr;
    MessageReader m_reader;
    QQueue<QJsonObject> m_requests;
    QTimer m_deadline;
    QByteArray m_stderr;
    QString m_sourceName;
    qint64 m_nextId = 1;
    qint64 m_pendingId = 0;
    bool m_handshake = false;
    bool m_capabilitiesOnly = false;
    bool m_networkInput = false;
    int m_inputFd = -1;
    std::unique_ptr<QTemporaryFile> m_snapshot;
    quint64 m_generation = 0;
};
}
