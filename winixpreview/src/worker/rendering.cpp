// SPDX-License-Identifier: GPL-3.0-or-later
#include "rendering.h"
#include "backend.h"
#include <cmath>

namespace WinixPreview {
StandaloneImageAllocationLimit::StandaloneImageAllocationLimit()
    : m_previous(QImageReader::allocationLimit())
{
    // Standalone readers such as PSD can decode a full source frame before
    // Qt scales it. Keep room for codec buffers within the 512 MiB scope,
    // and restore the lower embedded-image budget after each operation.
    QImageReader::setAllocationLimit(192);
}
StandaloneImageAllocationLimit::~StandaloneImageAllocationLimit()
{
    QImageReader::setAllocationLimit(m_previous);
}

QSize boundedRenderSize(QSizeF content, const QJsonObject &request, bool allowUpscale, int dimensionLimit)
{
    if (content.isEmpty() || !std::isfinite(content.width()) || !std::isfinite(content.height())) {
        return {};
    }
    const double ratio = content.height() / content.width();
    if (!std::isfinite(ratio) || ratio <= 0) {
        return {};
    }
    double width = qMin<double>(qMin(requestedWidth(request), dimensionLimit), dimensionLimit / ratio);
    width = qMin(width, std::sqrt(static_cast<double>(MaxRenderPixels) / ratio));
    if (!allowUpscale) {
        width = qMin(width, content.width());
    }
    const QSize result(qMax(1, static_cast<int>(std::floor(width))),
        qMax(1, static_cast<int>(std::floor(width * ratio))));
    return validRenderSize(result.width(), result.height()) ? result : QSize();
}
QSize orientedImageSize(const QImageReader &reader)
{
    auto size = reader.size();
    if (reader.transformation().testFlag(QImageIOHandler::TransformationRotate90)) {
        size.transpose();
    }
    return size;
}
QImage fitPreviewImage(QImage image, const QJsonObject &request)
{
    const auto target = boundedRenderSize(image.size(), request, false);
    if (target.isEmpty()) {
        return {};
    }
    if (image.size() == target) {
        return image;
    }
    return image.scaled(target, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}
QImage readPreviewImage(QImageReader &reader, const QJsonObject &request, int dimensionLimit)
{
    reader.setAutoTransform(true);
    const bool scalable = scalableImage(reader);
    const auto nativeSize = reader.size();
    if (nativeSize.isEmpty()) {
        // Some readers expose their dimensions only after a bounded decode.
        return fitPreviewImage(reader.read(), request);
    }
    const bool rotated = reader.transformation().testFlag(QImageIOHandler::TransformationRotate90);
    const auto target = boundedRenderSize(rotated ? nativeSize.transposed() : nativeSize, request, scalable, dimensionLimit);
    if (target.isEmpty()) {
        return {};
    }
    const auto decodeSize = rotated ? target.transposed() : target;
    if (scalable) {
        // SVG can render directly at the final size without a supersampled raster.
        reader.setScaledSize(decodeSize);
    } else {
        // Allow headroom for a smooth final raster reduction (at most 64 MiB).
        const auto intermediate = nativeSize.scaled(decodeSize * 2, Qt::KeepAspectRatio);
        if (intermediate.width() < nativeSize.width() || intermediate.height() < nativeSize.height()) {
            reader.setScaledSize(intermediate);
        }
    }
    auto image = reader.read();
    if (!image.isNull() && image.size() != target) {
        // The policy already fitted the aspect ratio to integer pixels. A
        // second aspect-ratio fit could unnecessarily discard another column.
        image = image.scaled(target, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }
    return image;
}
bool scalableImage(const QImageReader &reader)
{
    const auto format = reader.format().toLower();
    return format == "svg" || format == "svgz";
}
}
