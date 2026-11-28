// SPDX-License-Identifier: GPL-3.0-or-later
#include "backend.h"
#include "rendering.h"
#include <QBuffer>
#include <QFileInfo>
#include <QImageReader>
#include <utility>

namespace WinixPreview {
namespace {
class ImageBackend final : public Backend {
public:
    QJsonObject open(const Input &input) override
    {
        m_path = input.path;
        // Preserve the known format after mounting the input under a suffix-free name.
        m_format = input.mime == QStringLiteral("image/tiff") ? QByteArray("tiff") : QByteArray();
        if (input.mime == QStringLiteral("image/x-adobe-dng")) {
            // A DNG can also look like a TIFF. Prefer camera RAW only if its reader accepts the content.
            auto raw = std::make_unique<QImageReader>(m_path, "raw");
            if (raw->canRead()) {
                m_format = QByteArrayLiteral("raw");
                m_firstReader = std::move(raw);
            }
        }
        if (!m_firstReader) {
            m_firstReader = std::make_unique<QImageReader>(m_path, m_format);
            if (!m_firstReader->canRead()) {
                return {{"error", "This image reader cannot decode the file."}};
            }
        }
        auto &reader = *m_firstReader;
        const auto format = m_format.isEmpty() ? reader.format() : m_format;
        const StandaloneImageAllocationLimit allocationLimit;
        reader.setAutoTransform(true);
        if (format == "raw") {
            reader.setQuality(0);
        }
        auto size = orientedImageSize(reader);
        m_pages = qBound(1, reader.imageCount(), 10000);
        if (size.isEmpty()) {
            m_firstImage = reader.read();
            if (m_firstImage.isNull()) {
                return {{"error", decodeError(reader)}};
            }
            size = m_firstImage.size();
            m_firstReader.reset();
        }
        const bool scalable = format == "svg" || format == "svgz";
        m_largeVector = scalable && QFileInfo(m_path).size() > 512 * 1024;
        auto metadata = pageMetadata(m_pages, size, QStringLiteral("image"));
        metadata.insert("nativePixels", !scalable && !(format == "icns" && m_pages > 1));
        return metadata;
    }
    Message handle(const QJsonObject &request) override
    {
        const int page = request.value("page").toInt();
        if (request.value("op") != "render" || page < 0 || page >= m_pages) {
            return errorMessage(QStringLiteral("Invalid image page."));
        }
        if (page == 0 && !m_firstImage.isNull()) {
            return imageMessage(fitPreviewImage(std::exchange(m_firstImage, {}), request), page);
        }
        auto reader = page == 0 && m_firstReader ? std::move(m_firstReader) : std::make_unique<QImageReader>(m_path, m_format);
        const auto format = m_format.isEmpty() ? reader->format() : m_format;
        const StandaloneImageAllocationLimit allocationLimit;
        reader->setAutoTransform(true);
        if (page > 0 && !reader->jumpToImage(page)) {
            return errorMessage(QStringLiteral("This decoder does not expose additional frames."));
        }
        if (format == "raw") {
            // KDE's RAW reader prefers an embedded thumbnail at quality zero.
            reader->setQuality(0);
            const auto rawImage = fitPreviewImage(reader->read(), request);
            if (!rawImage.isNull()) {
                return imageMessage(rawImage, page);
            }
            const auto error = decodeError(*reader);
            reader.reset();
            if (page == 0 && m_format == "raw") {
                // A DNG may still contain a readable TIFF preview directory.
                const StandaloneImageAllocationLimit tiffLimit;
                QImageReader tiff(m_path, "tiff");
                const auto image = readPreviewImage(tiff, request);
                if (!image.isNull()) {
                    return imageMessage(image, page);
                }
            }
            return errorMessage(error);
        }
        // Keep large vectors usable even in wide or HiDPI viewports.
        const int dimensionLimit = m_largeVector ? 768 : MaxRenderDimension;
        const QImage image = readPreviewImage(*reader, request, dimensionLimit);
        if (image.isNull()) {
            return errorMessage(decodeError(*reader));
        }
        return imageMessage(image, page);
    }
private:
    static QString decodeError(const QImageReader &reader)
    {
        if (reader.error() == QImageReader::UnknownError || reader.error() == QImageReader::InvalidDataError) {
            return QStringLiteral("The image reader could not decode this file within the preview limits.");
        }
        return reader.errorString();
    }
    QString m_path;
    QByteArray m_format;
    std::unique_ptr<QImageReader> m_firstReader;
    QImage m_firstImage;
    int m_pages = 1;
    bool m_largeVector = false;
};
}
BackendDescriptor imageBackend()
{
    return {"image", {"image/*"}, [](const Input &i) {
#if WINIXPREVIEW_WITH_MAGICK
        // ImageMagick provides TIFF directory navigation on the tested Qt release.
        if (i.mime == QStringLiteral("image/tiff")) {
            return false;
        }
#endif
        if (i.mime.startsWith("audio/") || i.mime.startsWith("video/")) {
            // Some image plugins read the entire device while probing a media container.
            QBuffer prefix;
            prefix.setData(i.prefix);
            return prefix.open(QIODevice::ReadOnly) && QImageReader(&prefix).canRead();
        }
        return QImageReader(i.path).canRead();
    }, [] { return std::make_unique<ImageBackend>(); }};
}
}
