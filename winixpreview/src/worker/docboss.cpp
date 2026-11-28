// SPDX-License-Identifier: GPL-3.0-or-later
#include "backend.h"
#include "rendering.h"
#include <QFile>
#include <QFileInfo>
#include <cmath>
#include <cstdint>

extern "C" {
struct DocBossLayout;
struct DocBossRaster;
struct DocBossPageSize {
    float width;
    float height;
};
struct DocBossRasterView {
    const uchar *pixels;
    std::uint32_t width;
    std::uint32_t height;
};
DocBossLayout *winixpreview_docboss_open(const char *path, std::size_t byteLimit);
void winixpreview_docboss_close(DocBossLayout *layout);
std::size_t winixpreview_docboss_page_count(const DocBossLayout *layout);
DocBossPageSize winixpreview_docboss_page_size(const DocBossLayout *layout, std::size_t index);
DocBossRaster *winixpreview_docboss_render(const DocBossLayout *layout, std::size_t index,
    std::uint32_t width, std::uint32_t height);
DocBossRasterView winixpreview_docboss_raster_view(const DocBossRaster *raster);
void winixpreview_docboss_free_raster(DocBossRaster *raster);
}

namespace WinixPreview {
namespace {
constexpr auto DocMime = "application/msword";
constexpr auto DocxMime = "application/vnd.openxmlformats-officedocument.wordprocessingml.document";
constexpr std::size_t MaxWordBytes = 128 * 1024 * 1024;
constexpr std::size_t MaxWordPages = 10000;

bool isWordDocument(const Input &input)
{
    const bool compound = input.prefix.startsWith("\xD0\xCF\x11\xE0\xA1\xB1\x1A\xE1");
    if (input.mime == DocMime) {
        return compound || input.prefix.startsWith("\xDB\xA5");
    }
    return input.mime == DocxMime && (compound || hasOfficePartOverride(input.path,
        u"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
}

class DocBossBackend final : public Backend {
public:
    QJsonObject open(const Input &input) override
    {
        if (QFileInfo(input.path).size() > static_cast<qint64>(MaxWordBytes)) {
            return {{"error", "The Word document exceeds the 128 MiB preview limit."}};
        }
        m_layout.reset(winixpreview_docboss_open(QFile::encodeName(input.path).constData(), MaxWordBytes));
        if (!m_layout) {
            return {{"error", "The Word document is damaged, unsupported or requires a password."}};
        }
        const auto count = winixpreview_docboss_page_count(m_layout.get());
        const auto size = pageSize(0);
        if (count == 0 || count > MaxWordPages || size.isEmpty()) {
            return {{"error", "The Word document has no readable pages or exceeds the preview limits."}};
        }
        return pageMetadata(static_cast<int>(count), size, QStringLiteral("docboss"));
    }
    Message handle(const QJsonObject &request) override
    {
        const int page = request.value("page").toInt(-1);
        if (request.value("op") != "render" || !m_layout || page < 0
            || static_cast<std::size_t>(page) >= winixpreview_docboss_page_count(m_layout.get())) {
            return errorMessage(QStringLiteral("Invalid Word page."));
        }
        const auto index = static_cast<std::size_t>(page);
        const auto target = boundedRenderSize(pageSize(index), request);
        if (target.isEmpty()) {
            return errorMessage(QStringLiteral("Invalid Word page dimensions."));
        }
        const std::unique_ptr<DocBossRaster, decltype(&winixpreview_docboss_free_raster)> raster(
            winixpreview_docboss_render(m_layout.get(), index, static_cast<std::uint32_t>(target.width()),
                static_cast<std::uint32_t>(target.height())),
            winixpreview_docboss_free_raster);
        if (!raster) {
            return errorMessage(QStringLiteral("The Word page could not be rendered."));
        }
        const auto view = winixpreview_docboss_raster_view(raster.get());
        if (view.width > static_cast<std::uint32_t>(target.width())
            || view.height > static_cast<std::uint32_t>(target.height())) {
            return errorMessage(QStringLiteral("The Word page exceeds its output limit."));
        }
        return imageMessage(QImage(view.pixels, static_cast<int>(view.width), static_cast<int>(view.height),
            QImage::Format_RGBA8888), page);
    }
private:
    QSizeF pageSize(std::size_t index) const
    {
        const auto size = winixpreview_docboss_page_size(m_layout.get(), index);
        return std::isfinite(size.width) && std::isfinite(size.height) ? QSizeF(size.width, size.height) : QSizeF();
    }
    std::unique_ptr<DocBossLayout, decltype(&winixpreview_docboss_close)> m_layout{nullptr, winixpreview_docboss_close};
};
}

BackendDescriptor docbossBackend()
{
    return {"docboss", {DocMime, DocxMime}, isWordDocument, [] { return std::make_unique<DocBossBackend>(); }};
}
}
