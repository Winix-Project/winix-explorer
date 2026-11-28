// SPDX-License-Identifier: GPL-3.0-or-later
#include "playback.h"
#include "rendering.h"
#include <QFile>
#include <cmath>
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}

namespace WinixPreview {
namespace {
constexpr qint64 UsPerSecond = 1000000;

AVCodecContext *openDecoder(const AVStream *stream)
{
    const auto decoder = avcodec_find_decoder(stream->codecpar->codec_id);
    if (!decoder) { return nullptr; }
    auto context = avcodec_alloc_context3(decoder);
    if (context) {
        context->thread_count = 1;
        if (avcodec_parameters_to_context(context, stream->codecpar) < 0
            || avcodec_open2(context, decoder, nullptr) < 0) {
            avcodec_free_context(&context);
        }
    }
    return context;
}
}

bool openMediaFile(const QString &path, AVFormatContext **format)
{
    AVDictionary *options = nullptr;
    av_dict_set(&options, "protocol_whitelist", "file", 0);
    av_dict_set(&options, "probesize", "2097152", 0);
    av_dict_set(&options, "analyzeduration", "2000000", 0);
    const auto name = QFile::encodeName(path);
    const int status = avformat_open_input(format, name.constData(), nullptr, &options);
    av_dict_free(&options);
    return status >= 0 && avformat_find_stream_info(*format, nullptr) >= 0;
}

bool scaleVideoFrame(SwsContext *scaler, const AVFrame &frame, QImage &image)
{
    // libswscale copies four plane pointers and strides, including unused planes.
    uint8_t *pixels[4] = {image.bits()};
    const int strides[4] = {static_cast<int>(image.bytesPerLine())};
    return sws_scale(scaler, frame.data, frame.linesize, 0, frame.height, pixels, strides) == image.height();
}

PlaybackDecoder::~PlaybackDecoder()
{
    swr_free(&m_resampler);
    sws_freeContext(m_scaler);
    av_frame_free(&m_frame);
    av_packet_free(&m_packet);
    avcodec_free_context(&m_video);
    avcodec_free_context(&m_audio);
    avformat_close_input(&m_format);
}

bool PlaybackDecoder::open(const QString &path, int videoStream, int audioStream)
{
    if (!openMediaFile(path, &m_format)) { return false; }
    m_videoStream = videoStream;
    m_audioStream = audioStream;
    if (m_format->start_time != AV_NOPTS_VALUE) {
        m_originUs = qBound(-MaxPlaybackTimeUs, static_cast<qint64>(m_format->start_time), MaxPlaybackTimeUs);
    }
    if (videoStream >= 0) {
        if (static_cast<unsigned>(videoStream) >= m_format->nb_streams) { return false; }
        const auto stream = m_format->streams[videoStream];
        if (stream->codecpar->codec_type != AVMEDIA_TYPE_VIDEO || !(m_video = openDecoder(stream))) { return false; }
        const double rate = av_q2d(av_guess_frame_rate(m_format, stream, nullptr));
        if (std::isfinite(rate) && rate >= 1 && rate <= 240) {
            m_videoStepUs = qRound64(UsPerSecond / rate);
        }
    }
    if (audioStream >= 0) {
        if (static_cast<unsigned>(audioStream) >= m_format->nb_streams) { return false; }
        const auto stream = m_format->streams[audioStream];
        if (stream->codecpar->codec_type != AVMEDIA_TYPE_AUDIO || !(m_audio = openDecoder(stream))) { return false; }
    }
    for (unsigned int index = 0; index < m_format->nb_streams; ++index) {
        if (static_cast<int>(index) != videoStream && static_cast<int>(index) != audioStream) {
            m_format->streams[index]->discard = AVDISCARD_ALL;
        }
    }
    m_packet = av_packet_alloc();
    m_frame = av_frame_alloc();
    return m_packet && m_frame && (m_video || m_audio);
}

bool PlaybackDecoder::seek(qint64 positionUs)
{
    const int stream = m_video ? m_videoStream : m_audioStream;
    const auto timeBase = m_format->streams[stream]->time_base;
    if (timeBase.num <= 0 || timeBase.den <= 0) { return false; }
    const auto target = av_rescale_q(positionUs + m_originUs, AVRational{1, UsPerSecond}, timeBase);
    if (av_seek_frame(m_format, stream, target, AVSEEK_FLAG_BACKWARD) < 0) { return false; }
    if (m_video) { avcodec_flush_buffers(m_video); }
    if (m_audio) { avcodec_flush_buffers(m_audio); }
    swr_free(&m_resampler);
    av_packet_unref(m_packet);
    av_frame_unref(m_frame);
    m_receiving = nullptr;
    m_inputEnded = false;
    m_drainIndex = 0;
    m_seekUs = m_nextAudioUs = m_nextVideoUs = positionUs;
    return true;
}

qint64 PlaybackDecoder::timestamp(int stream, qint64 fallback) const
{
    const auto base = m_format->streams[stream]->time_base;
    if (m_frame->best_effort_timestamp == AV_NOPTS_VALUE || base.num <= 0 || base.den <= 0) { return fallback; }
    const auto value = av_rescale_q(m_frame->best_effort_timestamp, base, AVRational{1, UsPerSecond});
    return qBound(-MaxPlaybackTimeUs, static_cast<qint64>(value), MaxPlaybackTimeUs) - m_originUs;
}

Message PlaybackDecoder::videoFrame(int width)
{
    const auto position = timestamp(m_videoStream, m_nextVideoUs);
    m_nextVideoUs = position + m_videoStepUs;
    if (position < m_seekUs || position > MaxPlaybackTimeUs) { return {}; }
    const auto stream = m_format->streams[m_videoStream];
    const auto aspect = av_guess_sample_aspect_ratio(m_format, stream, m_frame);
    const double pixelAspect = aspect.num > 0 && aspect.den > 0 ? av_q2d(aspect) : 1;
    const QSizeF display(m_frame->width * pixelAspect, m_frame->height);
    if (display.isEmpty()) { return errorMessage(QStringLiteral("Invalid decoded video size.")); }
    const double ratio = display.height() / display.width();
    const double limit = qMin(static_cast<double>(MaxPlaybackVideoDimension) / ratio,
        std::sqrt(static_cast<double>(MaxPlaybackVideoPixels) / ratio));
    width = qMax(1, static_cast<int>(qMin<double>(qBound(1, width, MaxPlaybackVideoDimension), limit)));
    auto size = boundedRenderSize(display, {{"width", width}}, false);
    // Even an extreme sample aspect ratio must fit when rounded to one pixel wide.
    size.setHeight(qMin(size.height(), MaxPlaybackVideoDimension));
    QImage image(size, QImage::Format_RGBA8888);
    if (image.isNull()) { return errorMessage(QStringLiteral("Could not allocate a video frame.")); }
    m_scaler = sws_getCachedContext(m_scaler, m_frame->width, m_frame->height, static_cast<AVPixelFormat>(m_frame->format),
        image.width(), image.height(), AV_PIX_FMT_RGBA, SWS_BILINEAR, nullptr, nullptr, nullptr);
    if (!m_scaler) { return errorMessage(QStringLiteral("Could not convert a video frame.")); }
    if (!scaleVideoFrame(m_scaler, *m_frame, image)) {
        return errorMessage(QStringLiteral("Could not scale a video frame."));
    }
    auto result = imageMessage(image, 0);
    result.header.insert("stream", "video");
    result.header.insert("positionUs", position);
    return result;
}

Message PlaybackDecoder::audioFrame(bool flushing)
{
    if (!flushing) {
        const int channels = m_frame->ch_layout.nb_channels;
        if (channels < 1 || channels > 32 || m_frame->sample_rate < 1 || m_frame->sample_rate > 384000
            || m_frame->nb_samples < 1 || m_frame->nb_samples > 384000) {
            return errorMessage(QStringLiteral("Unsupported decoded audio parameters."));
        }
        if (!m_resampler || m_audioRate != m_frame->sample_rate || m_audioFormat != m_frame->format || m_audioChannels != channels) {
            swr_free(&m_resampler);
            AVChannelLayout output = AV_CHANNEL_LAYOUT_STEREO;
            AVChannelLayout input;
            av_channel_layout_default(&input, channels);
            if (swr_alloc_set_opts2(&m_resampler, &output, AV_SAMPLE_FMT_S16, PlaybackAudioRate,
                    m_frame->ch_layout.order == AV_CHANNEL_ORDER_UNSPEC ? &input : &m_frame->ch_layout,
                    static_cast<AVSampleFormat>(m_frame->format), m_frame->sample_rate, 0, nullptr) < 0
                || swr_init(m_resampler) < 0) {
                av_channel_layout_uninit(&input);
                return errorMessage(QStringLiteral("Could not initialize audio conversion."));
            }
            av_channel_layout_uninit(&input);
            m_audioRate = m_frame->sample_rate;
            m_audioFormat = m_frame->format;
            m_audioChannels = channels;
        }
    }
    if (!m_resampler) { return {}; }
    const int inputSamples = flushing ? 0 : m_frame->nb_samples;
    const int capacity = swr_get_out_samples(m_resampler, inputSamples);
    if (capacity < 0 || capacity > MaxPlaybackAudioFrames) { return errorMessage(QStringLiteral("Audio block exceeds its size limit.")); }
    if (capacity == 0) { return {}; }
    auto position = flushing ? m_nextAudioUs : timestamp(m_audioStream, m_nextAudioUs);
    if (std::abs(position - m_nextAudioUs) <= 2000) { position = m_nextAudioUs; }
    QByteArray pcm(capacity * PlaybackAudioFrameBytes, Qt::Uninitialized);
    uint8_t *output[] = {reinterpret_cast<uint8_t *>(pcm.data())};
    const int converted = swr_convert(m_resampler, output, capacity,
        flushing ? nullptr : const_cast<const uint8_t **>(m_frame->extended_data), inputSamples);
    if (converted < 0) { return errorMessage(QStringLiteral("Could not convert an audio block.")); }
    pcm.resize(converted * PlaybackAudioFrameBytes);
    m_nextAudioUs = position + converted * UsPerSecond / PlaybackAudioRate;
    if (position < m_seekUs) {
        const auto skip = qMin<qint64>(converted, ((m_seekUs - position) * PlaybackAudioRate + UsPerSecond - 1) / UsPerSecond);
        pcm.remove(0, skip * PlaybackAudioFrameBytes);
        position = qMax(m_seekUs, position + skip * UsPerSecond / PlaybackAudioRate);
    }
    if (pcm.isEmpty() || position > MaxPlaybackTimeUs) { return {}; }
    return {{{"stream", "audio"}, {"format", "pcm-s16"}, {"positionUs", position}}, std::move(pcm)};
}

Message PlaybackDecoder::read(int width)
{
    for (int attempt = 0; attempt < 512; ++attempt) {
        if (m_receiving) {
            const int status = avcodec_receive_frame(m_receiving, m_frame);
            if (status == 0) {
                auto message = m_receiving == m_video ? videoFrame(width) : audioFrame(false);
                av_frame_unref(m_frame);
                if (!message.header.isEmpty()) { return message; }
                continue;
            }
            if (status != AVERROR(EAGAIN) && status != AVERROR_EOF) {
                return errorMessage(QStringLiteral("Media decoding failed."));
            }
            m_receiving = nullptr;
        }
        if (m_inputEnded) {
            if (m_drainIndex < 2) {
                auto decoder = m_drainIndex++ == 0 ? m_video : m_audio;
                if (decoder && avcodec_send_packet(decoder, nullptr) >= 0) { m_receiving = decoder; }
                continue;
            }
            auto tail = audioFrame(true);
            return tail.header.isEmpty() ? Message{{{"stream", "end"}}, {}} : tail;
        }
        const int status = av_read_frame(m_format, m_packet);
        if (status == AVERROR_EOF) {
            m_inputEnded = true;
            continue;
        }
        if (status < 0) { return errorMessage(QStringLiteral("Could not read the media stream.")); }
        auto decoder = m_packet->stream_index == m_videoStream ? m_video
            : m_packet->stream_index == m_audioStream ? m_audio : nullptr;
        const int sent = decoder ? avcodec_send_packet(decoder, m_packet) : 0;
        av_packet_unref(m_packet);
        if (sent < 0) { return errorMessage(QStringLiteral("Could not decode a media packet.")); }
        m_receiving = decoder;
    }
    return {{{"stream", "pending"}}, {}};
}
}
