// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QString>

namespace WinixPreview {
constexpr qsizetype MaxHeaderBytes = 64 * 1024;
constexpr qsizetype MaxPayloadBytes = 16 * 1024 * 1024;
constexpr int MaxRenderDimension = 8192;
constexpr qint64 MaxRenderPixels = MaxPayloadBytes / 4;
constexpr int PlaybackAudioRate = 48000;
constexpr int PlaybackAudioChannels = 2;
constexpr int PlaybackAudioFrameBytes = PlaybackAudioChannels * 2;
constexpr int MaxPlaybackAudioFrames = PlaybackAudioRate;
constexpr int MaxPlaybackVideoDimension = 1280;
constexpr qint64 MaxPlaybackVideoPixels = 1280 * 720;
constexpr qint64 MaxPlaybackTimeUs = 7LL * 24 * 60 * 60 * 1000000;
constexpr bool validRenderSize(int width, int height)
{
    return width > 0 && height > 0 && width <= MaxRenderDimension && height <= MaxRenderDimension
        && static_cast<qint64>(width) * height <= MaxRenderPixels;
}
constexpr int ProtocolVersion = 1;
struct Message {
    QJsonObject header;
    QByteArray payload;
};
QByteArray encodeMessage(const Message &message);
class MessageReader {
public:
    bool append(const QByteArray &bytes, QList<Message> &messages, QString &error);
    void clear();
private:
    QByteArray m_buffer;
};
}
