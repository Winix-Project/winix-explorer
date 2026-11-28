// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <winixpreview/protocol.h>
#include <QImage>
#include <QImageReader>
#include <QJsonObject>
#include <QSizeF>

namespace WinixPreview {
class StandaloneImageAllocationLimit {
public:
    StandaloneImageAllocationLimit();
    ~StandaloneImageAllocationLimit();
    StandaloneImageAllocationLimit(const StandaloneImageAllocationLimit &) = delete;
    StandaloneImageAllocationLimit &operator=(const StandaloneImageAllocationLimit &) = delete;
private:
    const int m_previous;
};

// All dimensions here are physical pixels, independent of the host display.
QSize boundedRenderSize(QSizeF content, const QJsonObject &request, bool allowUpscale = true,
    int dimensionLimit = MaxRenderDimension);
QSize orientedImageSize(const QImageReader &reader);
bool scalableImage(const QImageReader &reader);
QImage fitPreviewImage(QImage image, const QJsonObject &request);
QImage readPreviewImage(QImageReader &reader, const QJsonObject &request, int dimensionLimit = MaxRenderDimension);
}
