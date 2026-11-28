// SPDX-License-Identifier: GPL-3.0-or-later
#include <winixpreview/options.h>

namespace WinixPreview {
QJsonObject VideoThumbnailPolicy::toJson() const
{
    const auto provider = selection == VideoFrameSelection::Totem ? "totem"
        : selection == VideoFrameSelection::FFmpegThumbs ? "ffmpegthumbs" : "exact-position";
    return {{"provider", provider}, {"seekPercentage", seekPercentage}};
}
std::optional<VideoThumbnailPolicy> VideoThumbnailPolicy::fromJson(const QJsonObject &object)
{
    VideoThumbnailPolicy policy;
    const auto provider = object.value("provider");
    if (provider == "totem") { policy.selection = VideoFrameSelection::Totem; }
    else if (provider == "ffmpegthumbs") { policy.selection = VideoFrameSelection::FFmpegThumbs; }
    else if (!provider.isUndefined() && provider != "exact-position") { return std::nullopt; }
    const auto percentage = object.value("seekPercentage");
    if (!percentage.isUndefined()) {
        const auto value = percentage.toInteger(-1);
        if (!percentage.isDouble() || value < 0 || value > 95) { return std::nullopt; }
        policy.seekPercentage = static_cast<int>(value);
    }
    return policy;
}
QJsonObject PreviewOptions::toJson() const
{
    const auto mode = videoPreviewMode == VideoPreviewMode::SingleFrame ? "single-frame"
        : videoPreviewMode == VideoPreviewMode::FrameSequence ? "frame-sequence" : "playback";
    return {{"videoPreviewMode", mode}, {"mediaAutoPlay", mediaAutoPlay},
        {"imageBackgroundEnabled", imageBackgroundEnabled},
        {"imageBackgroundColor", imageBackgroundColor.name(QColor::HexRgb)},
        {"excelWhiteBackground", excelWhiteBackground}};
}
std::optional<PreviewOptions> PreviewOptions::fromJson(const QJsonObject &object)
{
    PreviewOptions options;
    const auto value = object.value("videoPreviewMode");
    if (value == "single-frame") {
        options.videoPreviewMode = VideoPreviewMode::SingleFrame;
    } else if (value.isUndefined() || value == "frame-sequence") {
        // Old protocol clients still receive the frame sequence when omitted.
        options.videoPreviewMode = VideoPreviewMode::FrameSequence;
    } else if (value != "playback") {
        return std::nullopt;
    }
    const auto autoplay = object.value("mediaAutoPlay");
    if (!autoplay.isUndefined()) {
        if (!autoplay.isBool()) { return std::nullopt; }
        options.mediaAutoPlay = autoplay.toBool();
    }
    const auto enabled = object.value("imageBackgroundEnabled");
    if (!enabled.isUndefined()) {
        if (!enabled.isBool()) { return std::nullopt; }
        options.imageBackgroundEnabled = enabled.toBool();
    }
    const auto color = object.value("imageBackgroundColor");
    if (!color.isUndefined()) {
        const auto name = color.toString();
        if (!color.isString() || name.size() != 7 || !name.startsWith('#')) {
            return std::nullopt;
        }
        options.imageBackgroundColor = QColor(name);
        if (!options.imageBackgroundColor.isValid()) { return std::nullopt; }
    }
    const auto excelBackground = object.value("excelWhiteBackground");
    if (!excelBackground.isUndefined()) {
        if (!excelBackground.isBool()) { return std::nullopt; }
        options.excelWhiteBackground = excelBackground.toBool();
    }
    return options;
}
}
