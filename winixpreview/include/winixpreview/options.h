// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QColor>
#include <QJsonObject>
#include <optional>

namespace WinixPreview {
enum class VideoPreviewMode { SingleFrame, FrameSequence, Playback };

enum class VideoFrameSelection { ExactPosition, FFmpegThumbs, Totem };
// A transient host hint, separate from saved user preferences. A file manager
// chooses its thumbnail provider; the worker implements bounded frame selection.
struct VideoThumbnailPolicy {
    VideoFrameSelection selection = VideoFrameSelection::ExactPosition;
    int seekPercentage = 20;
    QJsonObject toJson() const;
    static std::optional<VideoThumbnailPolicy> fromJson(const QJsonObject &object);
    bool operator==(const VideoThumbnailPolicy &) const = default;
};

// A snapshot of engine preferences. Adapters can override it per session without
// changing the shared user settings; workers receive only this bounded object.
struct PreviewOptions {
    VideoPreviewMode videoPreviewMode = VideoPreviewMode::Playback;
    bool imageBackgroundEnabled = false;
    QColor imageBackgroundColor = Qt::white;
    bool mediaAutoPlay = false;
    bool excelWhiteBackground = true;
    QJsonObject toJson() const;
    static std::optional<PreviewOptions> fromJson(const QJsonObject &object);
    bool operator==(const PreviewOptions &) const = default;
};
}
