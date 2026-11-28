// SPDX-License-Identifier: GPL-3.0-or-later
#include "playbackview.h"
#include <winixpreview/session.h>
#include <QAudioDevice>
#include <QAudioSink>
#include <QHBoxLayout>
#include <QIcon>
#include <QIODevice>
#include <QMediaDevices>
#include <QMouseEvent>
#include <QPainter>
#include <QSignalBlocker>
#include <QSlider>
#include <QStyle>
#include <QStyleOptionSlider>
#include <QToolButton>
#include <QVBoxLayout>
#include <functional>

namespace WinixPreview {
namespace {
constexpr qint64 UsPerSecond = 1000000;
constexpr qint64 AudioBytesPerSecond = PlaybackAudioRate * PlaybackAudioFrameBytes;
constexpr qint64 AudioBufferBytes = AudioBytesPerSecond * 500 / 1000;
constexpr qint64 AudioReadAheadBytes = AudioBytesPerSecond * 500 / 1000;
constexpr qint64 AudioPrerollBytes = AudioBytesPerSecond * 300 / 1000;
constexpr qsizetype VideoReadAheadFrames = 8;

class PlaybackSlider final : public QSlider {
public:
    explicit PlaybackSlider(QWidget *parent) : QSlider(Qt::Horizontal, parent) {}

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->buttons() != Qt::LeftButton) {
            QSlider::mousePressEvent(event);
            return;
        }

        QStyleOptionSlider option;
        initStyleOption(&option);
        const auto handle = style()->subControlRect(QStyle::CC_Slider, &option, QStyle::SC_SliderHandle, this);
        const auto point = event->position().toPoint();
        if (handle.contains(point)) {
            QSlider::mousePressEvent(event);
            return;
        }

        const auto groove = style()->subControlRect(QStyle::CC_Slider, &option, QStyle::SC_SliderGroove, this);
        const int span = groove.width() - handle.width();
        if (span > 0) {
            const int firstCenter = groove.left() + (handle.center().x() - handle.left());
            setValue(QStyle::sliderValueFromPosition(minimum(), maximum(), point.x() - firstCenter, span, option.upsideDown));
        }
        event->accept();
    }
};

QString timeLabel(qint64 us)
{
    const qint64 seconds = us / UsPerSecond;
    const auto minutes = QStringLiteral("%1:%2").arg(seconds / 60 % 60, 2, 10, QLatin1Char('0'))
        .arg(seconds % 60, 2, 10, QLatin1Char('0'));
    return seconds >= 3600 ? QStringLiteral("%1:%2").arg(seconds / 3600).arg(minutes) : minutes;
}
}

class PlaybackView::Surface final : public QWidget {
public:
    Surface(QWidget *parent, std::function<void()> toggle) : QWidget(parent), m_toggle(std::move(toggle))
    {
        setCursor(Qt::PointingHandCursor);
        QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
        setObjectName(QStringLiteral("mediaSurface"));
    }
    void showImage(QImage image)
    {
        const bool sizeChanged = m_image.size() != image.size();
        m_image = std::move(image);
        if (sizeChanged) { updateGeometry(); }
        update();
    }
    void setMediaType(bool video)
    {
        m_icon = QIcon::fromTheme(video ? QStringLiteral("video-x-generic") : QStringLiteral("audio-x-generic"));
        m_iconSize = video ? 64 : 80;
        updateGeometry();
        update();
    }
    int heightForWidth(int width) const override
    {
        return m_image.isNull() ? qMin(width, m_iconSize)
            : qRound(qMin<qreal>(QWIDGETSIZE_MAX, qreal(width) * m_image.height() / m_image.width()));
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        if (m_image.isNull()) {
            const int edge = qMin(m_iconSize, qMin(width(), height()));
            QRect target(0, 0, edge, edge);
            target.moveCenter(rect().center());
            m_icon.paint(&painter, target);
            return;
        }
        QRect target(QPoint(), m_image.size().scaled(size(), Qt::KeepAspectRatio));
        target.moveCenter(rect().center());
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.drawImage(target, m_image);
    }
    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && rect().contains(event->position().toPoint())) {
            m_toggle();
        }
    }
private:
    QImage m_image;
    QIcon m_icon;
    int m_iconSize = 80;
    std::function<void()> m_toggle;
};

PlaybackView::PlaybackView(Session &session, QWidget *parent)
    : QWidget(parent), m_session(session)
    , m_surface(new Surface(this, [this] { setPlaying(!m_playing); }))
    , m_toggle(new QToolButton(this)), m_slider(new PlaybackSlider(this))
{
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);
    layout->addStretch();
    layout->addWidget(m_surface);
    auto controls = new QHBoxLayout;
    m_toggle->setObjectName(QStringLiteral("mediaPlayPause"));
    m_toggle->setAutoRaise(true);
    const int iconSize = style()->pixelMetric(QStyle::PM_SmallIconSize);
    m_toggle->setIconSize(QSize(iconSize, iconSize));
    m_slider->setObjectName(QStringLiteral("mediaSeek"));
    m_slider->setAccessibleName(tr("Playback position"));
    m_slider->setTracking(false);
    m_slider->setSingleStep(5000);
    m_slider->setPageStep(30000);
    controls->addWidget(m_toggle);
    controls->addWidget(m_slider, 1);
    layout->addLayout(controls);
    layout->addStretch();

    connect(m_toggle, &QToolButton::clicked, this, [this] { setPlaying(!m_playing); });
    connect(m_slider, &QSlider::valueChanged, this, [this](int milliseconds) { seek(qint64(milliseconds) * 1000); });
    connect(m_slider, &QSlider::sliderMoved, this, [this](int milliseconds) {
        m_slider->setToolTip(timeLabel(qint64(milliseconds) * 1000) + QStringLiteral(" / ") + timeLabel(m_duration));
    });
    m_tick.setTimerType(Qt::PreciseTimer);
    m_tick.setInterval(10);
    connect(&m_tick, &QTimer::timeout, this, &PlaybackView::pump);
    clear();
}

PlaybackView::~PlaybackView() = default;

void PlaybackView::open(const QJsonObject &info, bool autoplay)
{
    clear();
    m_hasVideo = info.value("hasVideo").toBool();
    m_hasAudio = info.value("hasAudio").toBool();
    m_duration = qBound<qint64>(0, info.value("playbackDurationUs").toInteger(), MaxPlaybackTimeUs);
    m_seekable = m_duration >= 1000 && info.value("playbackSeekable").toBool();
    m_surface->setMediaType(m_hasVideo);
    const QSignalBlocker blocker(m_slider);
    m_slider->setRange(0, static_cast<int>(m_duration / 1000));
    m_slider->setEnabled(m_seekable);
    updateControls();
    const bool hasPoster = info.value("posterAvailable").toBool();
    if (!(autoplay ? m_hasVideo : hasPoster)) {
        notifyContentAvailable();
    }
    if (hasPoster) {
        m_session.request({{"op", "render"}, {"page", 0}, {"width", MaxPlaybackVideoDimension}});
    }
    if (autoplay) { setPlaying(true); }
}

void PlaybackView::clear()
{
    m_contentAvailable = false;
    m_playing = m_finished = m_previewSeek = m_seekable = m_hasVideo = m_hasAudio = false;
    m_duration = 0;
    m_seek.reset();
    m_request = Request::None;
    m_poster = {};
    m_surface->showImage({});
    resetTimeline(0);
    m_tick.stop();
    m_slider->setEnabled(false);
    updateControls();
}

void PlaybackView::setPoster(QImage image)
{
    m_poster = std::move(image);
    if (!m_started && !m_playing && !m_seek) {
        m_surface->showImage(m_poster);
        notifyContentAvailable();
    }
}

void PlaybackView::setPlaying(bool playing)
{
    if ((!m_hasVideo && !m_hasAudio) || playing == m_playing) { return; }
    if (!playing) {
        m_position = qMax(m_position, currentPosition());
        m_clock.invalidate();
        if (m_sink) { m_sink->suspend(); }
        m_playing = false;
        m_tick.stop();
        updateControls();
        return;
    }

    m_playing = true;
    m_previewSeek = false;
    if (m_finished || (!m_started && !m_seek && m_request == Request::None)) {
        seek(0);
        return;
    }
    if (m_sink) { m_sink->resume(); }
    m_clockBase = m_position;
    m_tick.start();
    pump();
    updateControls();
}

void PlaybackView::resetTimeline(qint64 position)
{
    if (m_sink) { m_sink->reset(); }
    m_output = nullptr;
    m_sink.reset();
    m_audio.clear();
    m_video.clear();
    m_clock.invalidate();
    m_written = m_queuedAudio = 0;
    m_position = m_clockBase = m_audioOrigin = m_lastVideo = position;
    m_started = false;
    m_audioEnded = !m_hasAudio;
    m_videoEnded = !m_hasVideo;
}

void PlaybackView::seek(qint64 position)
{
    if (!m_hasVideo && !m_hasAudio) { return; }
    m_finished = false;
    m_previewSeek = !m_playing && m_hasVideo;
    resetTimeline(position);
    m_seek = position;
    updateControls();
    pump();
}

void PlaybackView::reply(const QJsonObject &header, const QByteArray &payload)
{
    const auto op = header.value("op");
    const auto request = m_request;
    const bool audio = request == Request::Audio;
    const bool video = request == Request::Video;
    if ((request != Request::Seek || op != "playback-seek")
        && (!(audio || video) || op != "playback-read")) {
        fail(tr("Unexpected media reply."));
        return;
    }
    m_request = Request::None;
    if (m_seek) {
        pump();
        return;
    }
    if (request == Request::Seek) {
        if (!payload.isEmpty() || header.value("positionUs").toInteger(-1) != m_position) {
            fail(tr("Invalid media position."));
            return;
        }
        m_started = true;
    } else {
        const auto stream = header.value("stream");
        const auto position = header.value("positionUs").toInteger(-1);
        if (stream == "video" && video && position >= m_audioOrigin && position <= MaxPlaybackTimeUs) {
            const int width = header.value("width").toInt();
            const int height = header.value("height").toInt();
            if (!validRenderSize(width, height) || width > MaxPlaybackVideoDimension || height > MaxPlaybackVideoDimension
                || qint64(width) * height > MaxPlaybackVideoPixels || qint64(width) * height * 4 != payload.size()
                || header.value("format") != "rgba8888") {
                fail(tr("Invalid video frame received from worker."));
                return;
            }
            if (m_video.size() < VideoReadAheadFrames) {
                const QImage frame(reinterpret_cast<const uchar *>(payload.constData()), width, height, QImage::Format_RGBA8888);
                m_video.enqueue({position, frame.copy()});
            }
        } else if (stream == "audio" && audio && position >= m_audioOrigin && position <= MaxPlaybackTimeUs) {
            if (header.value("format") != "pcm-s16" || payload.isEmpty() || payload.size() % PlaybackAudioFrameBytes
                || payload.size() > MaxPlaybackAudioFrames * PlaybackAudioFrameBytes) {
                fail(tr("Invalid audio block received from worker."));
                return;
            }
            const auto frame = ((position - m_audioOrigin) * PlaybackAudioRate + UsPerSecond / 2) / UsPerSecond;
            m_audio.enqueue({frame * PlaybackAudioFrameBytes, payload});
            m_queuedAudio += payload.size();
        } else if (stream == "end" && payload.isEmpty()) {
            if (audio) { m_audioEnded = true; }
            if (video) { m_videoEnded = true; }
        } else if (stream == "pending" && payload.isEmpty()) {
            if (m_playing || m_previewSeek) { m_tick.start(); }
            return;
        } else {
            fail(tr("Invalid media data received from worker."));
            return;
        }
    }
    pump();
}

bool PlaybackView::writeAudio()
{
    if (m_audio.isEmpty()) { return true; }
    if (!m_sink) {
        if ((!m_audioEnded && m_queuedAudio < AudioPrerollBytes) || (!m_videoEnded && m_video.isEmpty())) { return true; }
        const auto device = QMediaDevices::defaultAudioOutput();
        QAudioFormat format;
        format.setSampleFormat(QAudioFormat::Int16);
        format.setSampleRate(PlaybackAudioRate);
        format.setChannelCount(PlaybackAudioChannels);
        if (device.isNull() || !device.isFormatSupported(format)) {
            fail(tr("No compatible audio output is available."));
            return false;
        }
        m_sink = std::make_unique<QAudioSink>(device, format);
        m_sink->setBufferSize(AudioBufferBytes);
        m_output = m_sink->start();
        if (!m_output || m_sink->error() != QAudio::NoError) {
            fail(tr("Could not start audio output."));
            return false;
        }
    }

    static const QByteArray silence(AudioBufferBytes, '\0');
    while (!m_audio.isEmpty()) {
        const auto &block = m_audio.head();
        const qint64 free = m_sink->bytesFree() / PlaybackAudioFrameBytes * PlaybackAudioFrameBytes;
        const qint64 offset = m_written - block.firstByte;
        if (offset >= block.bytes.size()) {
            m_queuedAudio -= block.bytes.size();
            m_audio.dequeue();
            continue;
        }
        if (free <= 0) { break; }
        const qint64 bytes = offset < 0
            ? m_output->write(silence.constData(), qMin(qMin(free, -offset), qint64(silence.size())))
            : m_output->write(block.bytes.constData() + offset, qMin(free, block.bytes.size() - offset));
        if (bytes < 0 || bytes % PlaybackAudioFrameBytes) {
            fail(tr("Could not write to audio output."));
            return false;
        }
        if (bytes == 0) { break; }
        m_written += bytes;
    }
    return true;
}

qint64 PlaybackView::currentPosition() const
{
    if (!m_playing) { return m_position; }
    if (m_clock.isValid()) { return m_clockBase + m_clock.nsecsElapsed() / 1000; }
    if (m_sink) {
        const qint64 writtenUs = m_written * UsPerSecond / AudioBytesPerSecond;
        return m_audioOrigin + qBound<qint64>(0, m_sink->processedUSecs(), writtenUs);
    }
    return m_position;
}

void PlaybackView::pump()
{
    if (m_seek && m_request == Request::None) {
        m_request = Request::Seek;
        m_session.request({{"op", "playback-seek"}, {"positionUs", *m_seek}, {"independentStreams", true}});
        m_seek.reset();
        return;
    }
    if (m_seek || !m_started) { return; }

    if (m_playing) {
        if (!m_tick.isActive()) { m_tick.start(); }
        if (m_sink && m_sink->state() == QAudio::StoppedState && m_sink->error() != QAudio::NoError) {
            fail(tr("Audio output stopped."));
            return;
        }
        if (!writeAudio()) { return; }
        m_position = qMax(m_position, currentPosition());
        const bool audioDrained = m_audioEnded && m_audio.isEmpty() && (!m_sink || m_sink->state() == QAudio::IdleState);
        if (!m_clock.isValid() && audioDrained && (!m_video.isEmpty() || m_videoEnded)) {
            m_clockBase = m_position;
            m_clock.start();
        }
        while (!m_video.isEmpty() && m_video.head().position <= m_position + 5000) {
            auto frame = m_video.dequeue();
            m_lastVideo = frame.position;
            if (m_video.isEmpty() || m_video.head().position > m_position + 5000) {
                m_surface->showImage(std::move(frame.image));
                notifyContentAvailable();
            }
        }
        if (m_videoEnded && audioDrained && m_video.isEmpty() && (!m_hasVideo || m_position >= m_lastVideo + 40000)) {
            finish();
            return;
        }
        updatePosition();
    } else if (m_previewSeek && (!m_video.isEmpty() || m_videoEnded)) {
        if (!m_video.isEmpty()) { m_surface->showImage(m_video.head().image); }
        else { m_surface->showImage(m_poster); }
        m_previewSeek = false;
        m_tick.stop();
    }

    const auto consumed = (m_position - m_audioOrigin) * AudioBytesPerSecond / UsPerSecond;
    const auto buffered = m_queuedAudio + qMax<qint64>(0, m_written - consumed);
    const bool needAudio = m_playing && !m_audioEnded && m_queuedAudio < AudioReadAheadBytes;
    const bool needVideo = (m_playing || m_previewSeek) && !m_videoEnded && m_video.size() < VideoReadAheadFrames;
    if (m_request == Request::None && (needAudio || needVideo)) {
        const bool audio = needAudio && (!needVideo || buffered < AudioPrerollBytes);
        m_request = audio ? Request::Audio : Request::Video;
        const auto width = qBound(1, qCeil(m_surface->width() * devicePixelRatioF()), MaxPlaybackVideoDimension);
        m_session.request({{"op", "playback-read"}, {"track", audio ? "audio" : "video"}, {"width", width}});
    }
}

void PlaybackView::updateControls()
{
    m_toggle->setIcon(QIcon::fromTheme(m_playing ? QStringLiteral("media-playback-pause") : QStringLiteral("media-playback-start"),
        style()->standardIcon(m_playing ? QStyle::SP_MediaPause : QStyle::SP_MediaPlay)));
    const auto action = m_playing ? tr("Pause") : tr("Play");
    m_toggle->setToolTip(action);
    m_toggle->setAccessibleName(action);
    m_toggle->setEnabled(m_hasVideo || m_hasAudio);
    updatePosition();
}

void PlaybackView::updatePosition()
{
    if (!m_slider->isSliderDown()) {
        const QSignalBlocker blocker(m_slider);
        m_slider->setValue(static_cast<int>(qBound<qint64>(0, m_position, m_duration) / 1000));
        m_slider->setToolTip(timeLabel(m_position) + QStringLiteral(" / ") + timeLabel(m_duration));
    }
}

void PlaybackView::finish()
{
    const auto end = m_duration > 0 ? m_duration : m_position;
    resetTimeline(end);
    m_playing = false;
    m_finished = true;
    m_tick.stop();
    m_surface->showImage(m_poster);
    updateControls();
    notifyContentAvailable();
}

void PlaybackView::notifyContentAvailable()
{
    if (!m_contentAvailable) {
        m_contentAvailable = true;
        Q_EMIT contentAvailable();
    }
}

void PlaybackView::fail(const QString &message)
{
    clear();
    Q_EMIT failed(message);
}
}
