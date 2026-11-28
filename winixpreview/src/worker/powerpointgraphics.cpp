// SPDX-License-Identifier: GPL-3.0-or-later
#include "powerpointgraphics.h"
#include <winixpreview/protocol.h>
#include <QBuffer>
#include <QImageReader>
#include <QPainter>
#include <QRegularExpression>
#include <QSvgRenderer>
#include <QXmlStreamReader>

namespace WinixPreview {
namespace {
constexpr qint64 MaxEncodedAssetBytes = 4 * 1024 * 1024;
constexpr qint64 MaxAssetPixels = 24 * 1024 * 1024;
constexpr int MaxAssetEdge = 1600;

bool safeSvg(QByteArrayView svg)
{
    static const QRegularExpression cssUrl(QStringLiteral(R"(url\s*\(\s*([^)]*))"),
        QRegularExpression::CaseInsensitiveOption);
    QXmlStreamReader xml(QByteArray::fromRawData(svg.data(), svg.size()));
    xml.setEntityExpansionLimit(0);
    int elements = 0;
    int depth = 0;
    while (!xml.atEnd()) {
        switch (xml.readNext()) {
        case QXmlStreamReader::DTD:
        case QXmlStreamReader::EntityReference:
        case QXmlStreamReader::ProcessingInstruction:
            return false;
        case QXmlStreamReader::EndElement:
            --depth;
            break;
        case QXmlStreamReader::StartElement:
            if (++elements > 40000 || ++depth > 128 || (elements == 1 && xml.name() != u"svg")
                || xml.name() == u"script" || xml.name() == u"style" || xml.name() == u"foreignObject") {
                return false;
            }
            for (const auto &attribute : xml.attributes()) {
                const auto value = attribute.value().trimmed();
                if (attribute.name() == u"base" || attribute.name() == u"src") {
                    return false;
                }
                if (attribute.name() == u"href") {
                    const bool local = xml.name() == u"image"
                        ? value.startsWith(u"data:image/png;base64,") || value.startsWith(u"data:image/jpeg;base64,")
                        : value.startsWith(u'#');
                    if (!value.isEmpty() && !local) {
                        return false;
                    }
                    continue;
                }
                if (value.contains(u"url", Qt::CaseInsensitive)) {
                    auto matches = cssUrl.globalMatch(value.toString());
                    while (matches.hasNext()) {
                        auto reference = matches.next().captured(1).trimmed();
                        if (reference.startsWith(u'\'') || reference.startsWith(u'"')) {
                            reference.remove(0, 1);
                        }
                        if (!reference.startsWith(u'#')) {
                            return false;
                        }
                    }
                }
            }
            break;
        default:
            break;
        }
    }
    return !xml.hasError() && elements > 0;
}

QImage rasterizeSvg(QSvgRenderer &renderer, QSize target, const QColor &background)
{
    if (!renderer.isValid() || renderer.animated() || !validRenderSize(target.width(), target.height())) {
        return {};
    }
    QImage result(target, QImage::Format_ARGB32_Premultiplied);
    if (!result.isNull()) {
        result.fill(background);
        QPainter painter(&result);
        renderer.render(&painter);
    }
    return result;
}

QByteArray imageUri(QByteArrayView data, bool jpeg)
{
    if (data.isEmpty() || data.size() > MaxEncodedAssetBytes) {
        return {};
    }
    const auto compressed = QByteArray::fromRawData(data.data(), data.size());
    return (jpeg ? QByteArray("data:image/jpeg;base64,") : QByteArray("data:image/png;base64,"))
        + compressed.toBase64();
}

}

QByteArray powerPointImageUri(QByteArrayView data, const QByteArray &mime)
{
    QImage image;
    bool jpeg = mime == "image/jpeg" || mime == "image/jpg";
    if (mime == "image/svg+xml") {
        if (data.size() > MaxPowerPointSvgBytes || !safeSvg(data)) {
            return {};
        }
        QSvgRenderer renderer(QByteArray::fromRawData(data.data(), data.size()));
        image = rasterizeSvg(renderer, renderer.defaultSize().scaled(MaxAssetEdge, MaxAssetEdge,
            Qt::KeepAspectRatio), Qt::transparent);
    } else {
        const QByteArray format = jpeg ? QByteArray("jpeg") : mime.startsWith("image/") ? mime.mid(6) : QByteArray();
        if (format != "png" && format != "jpeg" && format != "bmp" && format != "gif"
            && format != "tiff" && format != "webp") {
            return {};
        }
        QBuffer buffer;
        buffer.setData(QByteArray::fromRawData(data.data(), data.size()));
        if (!buffer.open(QIODevice::ReadOnly)) {
            return {};
        }
        QImageReader reader(&buffer, format);
        reader.setAutoDetectImageFormat(false);
        const auto size = reader.size();
        if (size.isEmpty() || qint64(size.width()) * size.height() > MaxAssetPixels) {
            return {};
        }
        if (qMax(size.width(), size.height()) <= MaxAssetEdge && (jpeg || format == "png")
            && data.size() <= MaxEncodedAssetBytes) {
            return imageUri(data, jpeg);
        }
        if (qMax(size.width(), size.height()) > MaxAssetEdge) {
            reader.setScaledSize(size.scaled(MaxAssetEdge, MaxAssetEdge, Qt::KeepAspectRatio));
        }
        image = reader.read();
    }
    QByteArray dataForSvg;
    QBuffer encoded(&dataForSvg);
    if (image.isNull() || !encoded.open(QIODevice::WriteOnly)
        || !image.save(&encoded, jpeg ? "JPEG" : "PNG", jpeg ? 88 : -1)) {
        return {};
    }
    return imageUri(dataForSvg, jpeg);
}

QImage renderPowerPointSvg(QByteArrayView svg, QSize target)
{
    if (target.isEmpty() || svg.isEmpty() || svg.size() > MaxPowerPointSvgBytes || !safeSvg(svg)) {
        return {};
    }
    QSvgRenderer renderer(QByteArray::fromRawData(svg.data(), svg.size()));
    return rasterizeSvg(renderer, target, Qt::white);
}
}
