// SPDX-License-Identifier: GPL-3.0-or-later
#include "backend.h"
#include "rendering.h"
#include <poppler-qt6.h>
#include <cmath>

namespace WinixPreview {
namespace {
class PdfBackend final : public Backend {
public:
    QJsonObject open(const Input &input) override
    {
        m_document = Poppler::Document::load(input.path);
        if (!m_document || m_document->isLocked()) {
            return {{"error", "The PDF is damaged or requires a password."}};
        }
        if (m_document->numPages() < 1 || m_document->numPages() > 100000) {
            return {{"error", "PDF page count exceeds its limit."}};
        }
        auto page = m_document->page(0);
        if (!page) {
            return {{"error", "PDF has no readable first page."}};
        }
        m_document->setRenderHint(Poppler::Document::Antialiasing);
        m_document->setRenderHint(Poppler::Document::TextAntialiasing);
        return pageMetadata(m_document->numPages(), page->pageSizeF(), QStringLiteral("pdf"));
    }
    Message handle(const QJsonObject &request) override
    {
        const int index = request.value("page").toInt(-1);
        if (request.value("op") != "render" || index < 0 || index >= m_document->numPages()) {
            return errorMessage(QStringLiteral("Invalid PDF page."));
        }
        auto page = m_document->page(index);
        if (!page || page->pageSizeF().isEmpty()) {
            return errorMessage(QStringLiteral("Invalid PDF page dimensions."));
        }
        const auto size = page->pageSizeF();
        const auto target = boundedRenderSize(size, request);
        const double scale = qMin(target.width() / size.width(), target.height() / size.height());
        if (!std::isfinite(scale) || scale <= 0) {
            return errorMessage(QStringLiteral("Invalid PDF rendering scale."));
        }
        return imageMessage(page->renderToImage(72 * scale, 72 * scale), index);
    }
private:
    std::unique_ptr<Poppler::Document> m_document;
};
}
BackendDescriptor pdfBackend()
{
    return {"pdf", {"application/pdf"}, [](const Input &i) { return i.prefix.startsWith("%PDF-"); }, [] { return std::make_unique<PdfBackend>(); }};
}
}
