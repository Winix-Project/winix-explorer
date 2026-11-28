// SPDX-License-Identifier: GPL-3.0-or-later
#include "backend.h"
#include "rendering.h"
#include <QFile>
#include <QFontDatabase>
#include <QPainter>

namespace WinixPreview {
namespace {
constexpr qint64 MaxFontBytes = 32 * 1024 * 1024;

class FontBackend final : public Backend {
public:
    QJsonObject open(const Input &input) override
    {
        QFile file(input.path);
        if (!file.open(QIODevice::ReadOnly) || file.size() > MaxFontBytes) {
            return {{"error", "Font exceeds its 32 MiB limit."}};
        }
        const auto bytes = file.read(MaxFontBytes + 1);
        if (bytes.size() > MaxFontBytes) {
            return {{"error", "Font exceeds its 32 MiB limit."}};
        }
        if (file.error() != QFileDevice::NoError) {
            return {{"error", "The font file could not be read."}};
        }
        const int id = QFontDatabase::addApplicationFontFromData(bytes);
        const auto families = QFontDatabase::applicationFontFamilies(id);
        if (families.isEmpty()) {
            return {{"error", "This font is not supported by the installed font engine."}};
        }
        m_family = families.first();
        return pageMetadata(1, QSizeF(900, 650), QStringLiteral("font"));
    }
    Message handle(const QJsonObject &request) override
    {
        if (request.value("op") != "render" || request.value("page").toInt(-1) != 0) {
            return errorMessage(QStringLiteral("Invalid font page."));
        }
        const auto size = boundedRenderSize(QSizeF(900, 650), request);
        const int width = size.width();
        QImage image(size, QImage::Format_RGBA8888);
        image.fill(Qt::white);
        QPainter painter(&image);
        painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        painter.scale(width / 900.0, width / 900.0);
        painter.setPen(Qt::black);
        painter.setFont(QFont(m_family, 24));
        painter.drawText(QRectF(30, 25, 840, 600), Qt::TextWordWrap,
            m_family + QStringLiteral("\n\nABCDEFGHIJKLMNOPQRSTUVWXYZ\nabcdefghijklmnopqrstuvwxyz\n0123456789 !@#$%&*()\n\nThe quick brown fox jumps over the lazy dog.\n\nمرحبا بالعالم — معاينة الخطوط"));
        return imageMessage(image, 0);
    }
private:
    QString m_family;
};
}
BackendDescriptor fontBackend()
{
    return {"font", {"font/*", "application/x-font-*"}, [](const Input &i) {
            return i.mime.startsWith("font/") || i.mime.startsWith("application/x-font-");
        }, [] { return std::make_unique<FontBackend>(); }};
}
}
