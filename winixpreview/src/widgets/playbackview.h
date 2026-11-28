// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QElapsedTimer>
#include <QImage>
#include <QQueue>
#include <QTimer>
#include <QWidget>
#include <memory>
#include <optional>

class QAudioSink;
class QIODevice;
class QSlider;
class QToolButton;

namespace WinixPreview {
class Session;

class PlaybackView final : public QWidget {
    Q_OBJECT
public:
    PlaybackView(Session &session, QWidget *parent);
    ~PlaybackView() override;
    void open(const QJsonObject &info, bool autoplay);
    void clear();
    void setPoster(QImage image);
    void reply(const QJsonObject &header, const QByteArray &payload);

Q_SIGNALS:
    void failed(const QString &message);
    void contentAvailable();

private:
    class Surface;
    enum class Request { None, Seek, Audio, Video };

    void setPlaying(bool playing);
    void seek(qint64 position);
    void resetTimeline(qint64 position);
    void pump();
    bool writeAudio();
    qint64 currentPosition() const;
    void updateControls();
    void updatePosition();
    void notifyContentAvailable();
    void finish();
    void fail(const QString &message);

    struct VideoFrame {
        qint64 position;
        QImage image;
    };
    struct AudioBlock {
        qint64 firstByte;
        QByteArray bytes;
    };

    Session &m_session;
    Surface *m_surface;
    QToolButton *m_toggle;
    QSlider *m_slider;
    QTimer m_tick;
    QElapsedTimer m_clock;
    QImage m_poster;
    QQueue<VideoFrame> m_video;
    QQueue<AudioBlock> m_audio;
    std::unique_ptr<QAudioSink> m_sink;
    QIODevice *m_output = nullptr;
    std::optional<qint64> m_seek;
    Request m_request = Request::None;
    qint64 m_duration = 0;
    qint64 m_position = 0;
    qint64 m_clockBase = 0;
    qint64 m_audioOrigin = 0;
    qint64 m_written = 0;
    qint64 m_lastVideo = 0;
    qsizetype m_queuedAudio = 0;
    bool m_hasVideo = false;
    bool m_hasAudio = false;
    bool m_seekable = false;
    bool m_started = false;
    bool m_playing = false;
    bool m_previewSeek = false;
    bool m_audioEnded = true;
    bool m_videoEnded = true;
    bool m_finished = false;
    bool m_contentAvailable = false;
};
}
