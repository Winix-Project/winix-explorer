// SPDX-License-Identifier: GPL-3.0-or-later
#include "backend.h"
#include "rendering.h"
#if WINIXPREVIEW_WITH_MAGICK
#include <MagickWand/MagickWand.h>
#include <QFile>
#include <QMimeDatabase>

namespace WinixPreview {
namespace {
void initializeMagick()
{
    static const bool initialized = [] {
        MagickWandGenesis();
        MagickSetResourceLimit(MemoryResource, 128 * 1024 * 1024);
        MagickSetResourceLimit(MapResource, 0);
        MagickSetResourceLimit(DiskResource, 0);
        MagickSetResourceLimit(ThreadResource, 1);
        MagickSetResourceLimit(WidthResource, 50000);
        MagickSetResourceLimit(HeightResource, 50000);
        return true;
    }();
    Q_UNUSED(initialized)
}
using Wand = std::unique_ptr<MagickWand, decltype(&DestroyMagickWand)>;
Wand newWand()
{
    initializeMagick();
    return Wand(NewMagickWand(), DestroyMagickWand);
}
class MagickBackend final : public Backend {
public:
    QJsonObject open(const Input &input) override
    {
        m_path = input.path;
        m_tiff = input.mime == QStringLiteral("image/tiff");
        auto wand = newWand();
        if (MagickPingImage(wand.get(), QFile::encodeName(m_path).constData()) == MagickFalse) {
            return {{"error", "The additional image decoder cannot read this file under the sandbox policy."}};
        }
        m_pages = static_cast<int>(qBound<size_t>(1, MagickGetNumberImages(wand.get()), 10000));
        auto metadata = pageMetadata(m_pages, QSizeF(static_cast<double>(MagickGetImageWidth(wand.get())),
            static_cast<double>(MagickGetImageHeight(wand.get()))), QStringLiteral("imagemagick"));
        metadata.insert("nativePixels", true);
        return metadata;
    }
    Message handle(const QJsonObject &request) override
    {
        const int page = request.value("page").toInt(-1);
        if (request.value("op") != "render" || page < 0 || page >= m_pages) {
            return errorMessage(QStringLiteral("Invalid additional image page."));
        }
        auto wand = newWand();
        const auto file = QFile::encodeName(m_path + QStringLiteral("[%1]").arg(page));
        if (MagickReadImage(wand.get(), file.constData()) == MagickFalse) {
            wand.reset();
            if (m_tiff) {
                const StandaloneImageAllocationLimit allocationLimit;
                QImageReader reader(m_path, "tiff");
                if (page == 0 || reader.jumpToImage(page)) {
                    const auto image = readPreviewImage(reader, request);
                    if (!image.isNull()) {
                        return imageMessage(image, page);
                    }
                }
            }
            return errorMessage(QStringLiteral("The image variant is unsupported or requires a disabled external helper."));
        }
        const size_t width = MagickGetImageWidth(wand.get());
        const size_t height = MagickGetImageHeight(wand.get());
        if (width < 1 || height < 1 || width > 50000 || height > 50000) {
            return errorMessage(QStringLiteral("Invalid image dimensions."));
        }
        const auto target = boundedRenderSize(QSize(static_cast<int>(width), static_cast<int>(height)), request, false);
        if (target.isEmpty() || MagickResizeImage(wand.get(), target.width(), target.height(), LanczosFilter) == MagickFalse) {
            return errorMessage(QStringLiteral("Could not resize this image."));
        }
        QImage image(target, QImage::Format_RGBA8888);
        if (MagickExportImagePixels(wand.get(), 0, 0, target.width(), target.height(), "RGBA", CharPixel, image.bits()) == MagickFalse) {
            return errorMessage(QStringLiteral("Could not export the image pixels."));
        }
        return imageMessage(image, page);
    }
private:
    QString m_path;
    int m_pages = 1;
    bool m_tiff = false;
};
}
QStringList additionalImageFormats()
{
    initializeMagick();
    size_t count = 0;
    char **formats = MagickQueryFormats("*", &count);
    QStringList result;
    for (size_t index = 0; index < count; ++index) {
        result.append(QString::fromLatin1(formats[index]));
        MagickRelinquishMemory(formats[index]);
    }
    MagickRelinquishMemory(formats);
    return result;
}
BackendDescriptor magickBackend()
{
    return {"imagemagick", {"image/*"}, [](const Input &input) {
        if (input.mime.startsWith("audio/") || input.mime.startsWith("video/")) {
            return false;
        }
        if (!input.mime.startsWith("image/") && looksLikeText(input.prefix)) {
            return false;
        }
        auto wand = newWand();
        return MagickPingImage(wand.get(), QFile::encodeName(input.path).constData()) != MagickFalse;
    }, [] { return std::make_unique<MagickBackend>(); }};
}
}
#else
namespace WinixPreview {
QStringList additionalImageFormats() { return {}; }
}
#endif
