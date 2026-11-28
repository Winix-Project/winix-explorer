// SPDX-License-Identifier: GPL-3.0-or-later
#include "backend.h"
#include "rendering.h"
#include "playback.h"
#include <QBuffer>
#include <QStringList>
#include <QtNumeric>
#include <algorithm>
#include <cmath>
#include <limits>
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libswscale/swscale.h>
}

namespace WinixPreview {
namespace {
QImage embeddedCover(AVFormatContext *format)
{
    constexpr int MaxCoverBytes = 32 * 1024 * 1024;
    struct Candidate { const AVPacket *packet; int priority; };
    QList<Candidate> candidates;
    const QStringList names{QStringLiteral("cover_land"), QStringLiteral("small_cover_land"),
        QStringLiteral("cover"), QStringLiteral("small_cover")};
    for (unsigned int index = 0; index < format->nb_streams; ++index) {
        const auto stream = format->streams[index];
        const auto packet = &stream->attached_pic;
        if (!(stream->disposition & AV_DISPOSITION_ATTACHED_PIC)
            || !packet->data || packet->size <= 0 || packet->size > MaxCoverBytes) {
            continue;
        }
        // Follow FFmpegThumbs' named-cover priority, then encoded image size.
        int priority = packet->size;
        if (const auto entry = av_dict_get(stream->metadata, "filename", nullptr, 0)) {
            const auto name = QString::fromUtf8(entry->value).section(QLatin1Char('.'), 0, 0);
            const auto named = names.indexOf(name);
            if (named >= 0) { priority = std::numeric_limits<int>::max() - static_cast<int>(named); }
        }
        candidates.append({packet, priority});
    }
    std::stable_sort(candidates.begin(), candidates.end(), [](const Candidate &left, const Candidate &right) {
        return left.priority > right.priority;
    });
    for (const auto &candidate : candidates) {
        // The demuxer owns these bytes. Decode inside the worker using the same
        // allocation and pixel limits as normal image previews.
        auto bytes = QByteArray::fromRawData(reinterpret_cast<const char *>(candidate.packet->data), candidate.packet->size);
        QBuffer buffer(&bytes);
        if (!buffer.open(QIODevice::ReadOnly)) { continue; }
        QImageReader reader(&buffer);
        auto image = readPreviewImage(reader, {{"width", MaxRenderDimension}});
        if (!image.isNull()) { return image; }
    }
    return {};
}

bool interestingFrame(const QImage &image)
{
    if (image.isNull()) { return false; }
    const auto rgb = image.convertToFormat(QImage::Format_RGB888);
    double sum = 0, squares = 0;
    const double count = static_cast<double>(rgb.width()) * rgb.height() * 3;
    for (int y = 0; y < rgb.height(); ++y) {
        const auto row = rgb.constScanLine(y);
        for (int x = 0; x < rgb.width() * 3; ++x) {
            sum += row[x];
            squares += static_cast<double>(row[x]) * row[x];
        }
    }
    return count > 1 && (squares - sum * sum / count) / (count - 1) > 256;
}

class MediaBackend final : public Backend {
public:
    ~MediaBackend() override
    {
        avcodec_free_context(&m_codec);
        avformat_close_input(&m_format);
    }
    QJsonObject open(const Input &input) override
    {
        av_log_set_level(AV_LOG_QUIET);
        m_path = input.path;
        if (!openMediaFile(m_path, &m_format)) {
            return {{"error", "The media file cannot be decoded."}};
        }
        const int audio = av_find_best_stream(m_format, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
        m_stream = av_find_best_stream(m_format, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
        m_duration = m_format->duration > 0 ? static_cast<double>(m_format->duration) / AV_TIME_BASE : 0;
        m_singleFrame = input.options.videoPreviewMode != VideoPreviewMode::FrameSequence;
        m_videoPlayback = input.options.videoPreviewMode == VideoPreviewMode::Playback;
        m_audioStream = audio >= 0 && avcodec_find_decoder(m_format->streams[audio]->codecpar->codec_id) ? audio : -1;
        m_playbackDurationUs = qBound<qint64>(0, static_cast<qint64>(m_format->duration), MaxPlaybackTimeUs);
        m_policy = input.thumbnailPolicy;
        // Cover images are not timeline streams. Keep sequence mode on the
        // actual video even if FFmpeg ranks an attached picture first.
        if (m_stream >= 0 && (m_format->streams[m_stream]->disposition & AV_DISPOSITION_ATTACHED_PIC)) {
            m_stream = -1;
            for (unsigned int index = 0; index < m_format->nb_streams; ++index) {
                const auto stream = m_format->streams[index];
                if (stream->codecpar->codec_type == AVMEDIA_TYPE_VIDEO
                    && !(stream->disposition & AV_DISPOSITION_ATTACHED_PIC)) {
                    m_stream = static_cast<int>(index);
                    break;
                }
            }
        }
        m_allowPlayback = (m_videoPlayback && m_stream >= 0) || (m_stream < 0 && m_audioStream >= 0);
        if (m_singleFrame || m_stream < 0) {
            m_cover = embeddedCover(m_format);
            if (!m_cover.isNull()) {
                auto metadata = pageMetadata(1, m_cover.size(), QStringLiteral("media-video"));
                metadata.insert("nativePixels", true);
                metadata.insert("durationSeconds", m_duration);
                metadata.insert("videoPreviewMode", input.options.toJson().value("videoPreviewMode"));
                metadata.insert("previewMode", "embedded cover");
                metadata.insert("previewSource", "embedded-cover");
                metadata.insert("thumbnailPolicy", m_policy.toJson());
                return playbackMetadata(metadata);
            }
        }
        if (m_stream < 0) {
            if (audio < 0) {
                return {{"error", "No readable audio or video stream was found."}};
            }
            const auto parameters = m_format->streams[audio]->codecpar;
            m_audioText = QStringLiteral("Audio preview\n\nCodec  %1\nDuration  %2 seconds\nSample rate  %3 Hz\nChannels  %4\nBit rate  %5 bit/s\n")
                .arg(QString::fromLatin1(avcodec_get_name(parameters->codec_id)))
                .arg(m_duration, 0, 'f', 2).arg(parameters->sample_rate)
                .arg(parameters->ch_layout.nb_channels).arg(m_format->bit_rate);
            return playbackMetadata({{"kind", "text"}, {"backend", "media-audio"}, {"chunks", 1}, {"durationSeconds", m_duration}});
        }
        const auto stream = m_format->streams[m_stream];
        const auto decoder = avcodec_find_decoder(stream->codecpar->codec_id);
        if (!decoder) {
            return {{"error", "The installed FFmpeg has no decoder for this video codec."}};
        }
        m_codec = avcodec_alloc_context3(decoder);
        if (!m_codec || avcodec_parameters_to_context(m_codec, stream->codecpar) < 0) {
            return {{"error", "Could not initialize the video decoder."}};
        }
        m_codec->thread_count = 1;
        if (avcodec_open2(m_codec, decoder, nullptr) < 0 || m_codec->width < 1 || m_codec->height < 1) {
            return {{"error", "Could not open the video decoder."}};
        }
        m_pages = m_singleFrame ? 1 : qBound(1, static_cast<int>(qMin(600.0, std::ceil(m_duration))), 600);
        if (m_singleFrame) {
            if (m_policy.selection == VideoFrameSelection::Totem) {
                // Totem seeks to key units and tries these positions in order,
                // retaining the first image whose RGB variance exceeds 256.
                for (const double fraction : {1.0 / 3, 2.0 / 3, 0.1, 0.9, 0.5}) {
                    m_singleTarget = std::floor(std::floor(m_duration * 1000) * fraction) / 1000;
                    m_singleImage = frameAt(m_singleTarget, VideoFrameSelection::Totem, MaxRenderDimension);
                    if (interestingFrame(m_singleImage) || m_duration <= 0) { break; }
                }
            } else {
                m_singleTarget = singleFrameTime();
                if (m_policy.selection == VideoFrameSelection::FFmpegThumbs) {
                    // FFmpegThumbs primes the decoder before its forward seek.
                    const auto initial = frameAt(0, VideoFrameSelection::Totem, MaxRenderDimension);
                    const auto initialTime = m_frameTime;
                    m_singleImage = frameAt(m_singleTarget, m_policy.selection, MaxRenderDimension);
                    if (m_singleImage.isNull()) {
                        m_singleImage = initial;
                        m_frameTime = initialTime;
                    }
                } else {
                    m_singleImage = frameAt(m_singleTarget, m_policy.selection, MaxRenderDimension);
                }
            }
            if (m_singleImage.isNull() && !m_videoPlayback) { return {{"error", "Could not select a video thumbnail."}}; }
        }
        auto metadata = QJsonObject{{"kind", "pages"}, {"backend", "media-video"}, {"pageCount", m_pages},
            {"pageWidth", m_codec->width}, {"pageHeight", m_codec->height},
            {"durationSeconds", m_duration}, {"videoPreviewMode", input.options.toJson().value("videoPreviewMode")},
            {"previewMode", m_singleFrame ? "single frame" : "seekable frame samples"},
            {"previewSource", m_singleFrame ? "video-frame" : "frame-sequence"},
            {"thumbnailPolicy", m_policy.toJson()}};
        if (m_singleFrame) {
            metadata.insert("sampleTargetSeconds", m_singleTarget);
            metadata.insert("sampleTimeSeconds", m_frameTime);
        }
        return playbackMetadata(metadata);
    }
    Message handle(const QJsonObject &request) override
    {
        if (request.value("op") == "playback-seek" && m_allowPlayback) {
            const auto position = request.value("positionUs").toInteger(-1);
            if (position < 0 || position > MaxPlaybackTimeUs || (m_playbackDurationUs && position > m_playbackDurationUs)) {
                return errorMessage(QStringLiteral("Invalid playback position."));
            }
            const bool split = request.value("independentStreams").toBool() && m_stream >= 0 && m_audioStream >= 0;
            const auto seekTracks = [this, position] {
                return m_playback->seek(position) && (!m_audioPlayback || m_audioPlayback->seek(position));
            };
            if (m_playback && split == bool(m_audioPlayback)) {
                if (seekTracks()) { return {{{"positionUs", position}}, {}}; }
                if (position > 0) { return errorMessage(QStringLiteral("Could not seek in this media file.")); }
            }
            // The poster is already retained. Release the thumbnail decoder
            // before opening a fresh timeline on the same pinned input.
            // A cursor per track keeps packet interleaving from blocking the other track.
            avcodec_free_context(&m_codec);
            avformat_close_input(&m_format);
            m_audioPlayback.reset();
            m_playback = std::make_unique<PlaybackDecoder>();
            if (split) { m_audioPlayback = std::make_unique<PlaybackDecoder>(); }
            if (!m_playback->open(m_path, m_stream, split ? -1 : m_audioStream)
                || (m_audioPlayback && !m_audioPlayback->open(m_path, -1, m_audioStream))
                || (position > 0 && !seekTracks())) {
                return errorMessage(QStringLiteral("Could not start media playback."));
            }
            return {{{"positionUs", position}}, {}};
        }
        if (request.value("op") == "playback-read" && m_playback) {
            if (m_audioPlayback) {
                const auto track = request.value("track");
                if (track == "audio") { return m_audioPlayback->read(1); }
                if (track != "video") { return errorMessage(QStringLiteral("Invalid playback track.")); }
            }
            return m_playback->read(requestedWidth(request));
        }
        if (!m_audioText.isEmpty() && request.value("op") == "text") {
            return {{{"chunk", 0}}, m_audioText.toUtf8()};
        }
        const int page = request.value("page").toInt(-1);
        if (request.value("op") != "render" || page < 0 || page >= m_pages) {
            return errorMessage(QStringLiteral("Invalid video frame request."));
        }
        if (!m_cover.isNull()) {
            const auto size = boundedRenderSize(m_cover.size(), request, false);
            return imageMessage(m_cover.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation), page);
        }
        if (!m_singleImage.isNull()) {
            const auto size = boundedRenderSize(m_singleImage.size(), request, false);
            return imageMessage(m_singleImage.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation), page);
        }
        if (!m_codec) { return errorMessage(QStringLiteral("Invalid video frame request.")); }
        const double seconds = m_pages > 1 ? page * (m_duration * 0.98) / (m_pages - 1) : 0;
        return imageMessage(frameAt(seconds, VideoFrameSelection::ExactPosition, requestedWidth(request)), page);
    }
private:
    QJsonObject playbackMetadata(QJsonObject metadata) const
    {
        if (m_videoPlayback && m_stream >= 0) { metadata.insert("kind", "playback"); }
        metadata.insert("hasVideo", m_stream >= 0);
        metadata.insert("hasAudio", m_audioStream >= 0);
        metadata.insert("playbackAvailable", m_allowPlayback);
        metadata.insert("playbackIndependentStreams", m_allowPlayback);
        metadata.insert("playbackDurationUs", m_playbackDurationUs);
        metadata.insert("playbackSeekable", m_playbackDurationUs > 0 && m_format->pb && (m_format->pb->seekable & AVIO_SEEKABLE_NORMAL));
        metadata.insert("posterAvailable", !m_cover.isNull() || !m_singleImage.isNull());
        return metadata;
    }
    QImage frameAt(double seconds, VideoFrameSelection selection, int width)
    {
        const auto stream = m_format->streams[m_stream];
        if (stream->time_base.num <= 0 || stream->time_base.den <= 0) {
            return {};
        }
        const double timeBase = av_q2d(stream->time_base);
        const auto start = stream->start_time == AV_NOPTS_VALUE ? 0 : stream->start_time;
        const bool forward = selection == VideoFrameSelection::FFmpegThumbs;
        const double offset = forward ? seconds * AV_TIME_BASE : seconds / timeBase;
        int64_t timestamp;
        if (!(offset >= 0 && offset < 0x1p63)
            || qAddOverflow(static_cast<int64_t>(offset), forward ? int64_t{0} : start, &timestamp)) {
            return {};
        }
        if (av_seek_frame(m_format, forward ? -1 : m_stream, timestamp, forward ? 0 : AVSEEK_FLAG_BACKWARD) >= 0) {
            avcodec_flush_buffers(m_codec);
        } else if (forward) {
            return {};
        }
        AVPacket *packet = av_packet_alloc();
        AVFrame *frame = av_frame_alloc();
        if (!packet || !frame) {
            av_frame_free(&frame);
            av_packet_free(&packet);
            return {};
        }
        bool found = false;
        for (int attempts = 0; attempts < 2000 && !found; ++attempts) {
            if (av_read_frame(m_format, packet) < 0) {
                avcodec_send_packet(m_codec, nullptr);
                found = avcodec_receive_frame(m_codec, frame) == 0;
                break;
            }
            if (packet->stream_index == m_stream && avcodec_send_packet(m_codec, packet) >= 0) {
                while (avcodec_receive_frame(m_codec, frame) == 0) {
                    const bool selected = selection == VideoFrameSelection::Totem
                        || (selection == VideoFrameSelection::FFmpegThumbs && (frame->flags & AV_FRAME_FLAG_KEY))
                        || (selection == VideoFrameSelection::ExactPosition
                            && (frame->best_effort_timestamp == AV_NOPTS_VALUE || frame->best_effort_timestamp >= timestamp));
                    if (selected) {
                        found = true;
                        break;
                    }
                }
            }
            av_packet_unref(packet);
        }
        QImage image;
        if (found && frame->width > 0 && frame->height > 0) {
            m_frameTime = frame->best_effort_timestamp == AV_NOPTS_VALUE ? seconds
                : static_cast<double>(static_cast<long double>(frame->best_effort_timestamp) - start) * timeBase;
            const QSize size = boundedRenderSize(QSize(frame->width, frame->height), {{"width", width}}, false);
            image = QImage(size, QImage::Format_RGBA8888);
            if (!image.isNull()) {
                auto *scaler = sws_getContext(frame->width, frame->height, static_cast<AVPixelFormat>(frame->format),
                    image.width(), image.height(), AV_PIX_FMT_RGBA, SWS_LANCZOS, nullptr, nullptr, nullptr);
                if (!scaler || !scaleVideoFrame(scaler, *frame, image)) {
                    image = {};
                }
                sws_freeContext(scaler);
            }
        }
        av_frame_free(&frame);
        av_packet_free(&packet);
        return image;
    }
    double singleFrameTime() const
    {
        if (m_policy.selection == VideoFrameSelection::FFmpegThumbs) {
            return std::floor(std::floor(m_duration) * m_policy.seekPercentage / 100.0);
        }
        return m_duration * m_policy.seekPercentage / 100.0;
    }
    AVFormatContext *m_format = nullptr;
    AVCodecContext *m_codec = nullptr;
    int m_stream = -1;
    int m_pages = 1;
    bool m_singleFrame = false;
    double m_duration = 0;
    QString m_audioText;
    QImage m_cover;
    QImage m_singleImage;
    VideoThumbnailPolicy m_policy;
    double m_singleTarget = 0;
    double m_frameTime = 0;
    QString m_path;
    std::unique_ptr<PlaybackDecoder> m_playback;
    std::unique_ptr<PlaybackDecoder> m_audioPlayback;
    int m_audioStream = -1;
    qint64 m_playbackDurationUs = 0;
    bool m_videoPlayback = false;
    bool m_allowPlayback = false;
};
}
BackendDescriptor mediaBackend()
{
    return {"media", {"audio/*", "video/*"}, [](const Input &input) {
        QByteArray probe = input.prefix;
        probe.append(QByteArray(AVPROBE_PADDING_SIZE, '\0'));
        AVProbeData data{};
        data.buf = reinterpret_cast<unsigned char *>(probe.data());
        data.buf_size = static_cast<int>(input.prefix.size());
        data.filename = "";
        int score = 0;
        const auto format = av_probe_input_format3(&data, 1, &score);
        return format && score >= AVPROBE_SCORE_MAX / 2;
    }, [] { return std::make_unique<MediaBackend>(); }};
}
}
