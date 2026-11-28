// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "backend.h"

struct AVFormatContext;
struct AVCodecContext;
struct AVPacket;
struct AVFrame;
struct SwrContext;
struct SwsContext;

namespace WinixPreview {
bool openMediaFile(const QString &path, AVFormatContext **format);
bool scaleVideoFrame(SwsContext *scaler, const AVFrame &frame, QImage &image);

// Each read returns at most one decoded frame or PCM block. The host controls
// the rate of reads, so an idle or paused player has no active decoding loop.
class PlaybackDecoder final {
public:
    ~PlaybackDecoder();
    bool open(const QString &path, int videoStream, int audioStream);
    bool seek(qint64 positionUs);
    Message read(int width);

private:
    Message videoFrame(int width);
    Message audioFrame(bool flushing);
    qint64 timestamp(int stream, qint64 fallback) const;

    AVFormatContext *m_format = nullptr;
    AVCodecContext *m_video = nullptr;
    AVCodecContext *m_audio = nullptr;
    AVCodecContext *m_receiving = nullptr;
    AVPacket *m_packet = nullptr;
    AVFrame *m_frame = nullptr;
    SwrContext *m_resampler = nullptr;
    SwsContext *m_scaler = nullptr;
    int m_videoStream = -1;
    int m_audioStream = -1;
    int m_audioRate = 0;
    int m_audioFormat = -1;
    int m_audioChannels = 0;
    int m_drainIndex = 0;
    bool m_inputEnded = false;
    qint64 m_originUs = 0;
    qint64 m_seekUs = 0;
    qint64 m_nextAudioUs = 0;
    qint64 m_nextVideoUs = 0;
    qint64 m_videoStepUs = 33333;
};
}
