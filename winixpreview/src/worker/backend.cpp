// SPDX-License-Identifier: GPL-3.0-or-later
#include "backend.h"
#include "../inputlimits.h"
#include <QFile>
#include <QImageReader>
#include <QUrl>
#include <QXmlStreamReader>
#include <archive.h>
#include <archive_entry.h>
#include <cmath>
#include <QJsonArray>
#include <KSyntaxHighlighting/Definition>
#include <KSyntaxHighlighting/Repository>
extern "C" {
#include <libavformat/avformat.h>
}

namespace WinixPreview {
int requestedWidth(const QJsonObject &request)
{
    return qBound(1, request.value("width").toInt(900), MaxRenderDimension);
}
QJsonObject pageMetadata(int count, QSizeF size, const QString &backend)
{
    if (size.isEmpty() || !std::isfinite(size.width()) || !std::isfinite(size.height())) {
        size = QSizeF(595, 842);
    }
    return {{"kind", "pages"}, {"pageCount", count}, {"pageWidth", size.width()},
        {"pageHeight", size.height()}, {"backend", backend}};
}

Message errorMessage(const QString &message)
{
    return {{{"error", message}}, {}};
}
Message imageMessage(const QImage &source, int page)
{
    if (source.isNull() || !validRenderSize(source.width(), source.height())) {
        return errorMessage(QStringLiteral("The decoder could not render this page."));
    }
    const QImage image = source.convertToFormat(QImage::Format_RGBA8888);
    const qint64 expected = static_cast<qint64>(image.width()) * image.height() * 4;
    if (image.width() <= 0 || image.height() <= 0 || expected > MaxPayloadBytes || image.bytesPerLine() != image.width() * 4) {
        return errorMessage(QStringLiteral("Rendered image exceeds its output limit."));
    }
    return {{{"page", page}, {"width", image.width()}, {"height", image.height()}, {"format", "rgba8888"}},
        QByteArray(reinterpret_cast<const char *>(image.constBits()), expected)};
}

namespace {
using ZipReader = std::unique_ptr<archive, decltype(&archive_read_free)>;

ZipReader openOfficeZip(const QString &path)
{
    ZipReader package(archive_read_new(), archive_read_free);
    if (!package || archive_read_support_format_zip_seekable(package.get()) != ARCHIVE_OK
        || archive_read_open_filename(package.get(), QFile::encodeName(path).constData(), 65536) != ARCHIVE_OK) {
        package.reset();
    }
    return package;
}

archive_entry *findZipEntry(archive *package, QByteArrayView name)
{
    archive_entry *entry = nullptr;
    for (int count = 0; count < 10000 && archive_read_next_header(package, &entry) == ARCHIVE_OK; ++count) {
        if (QByteArrayView(archive_entry_pathname(entry)).compare(name, Qt::CaseInsensitive) == 0) {
            return entry;
        }
    }
    return nullptr;
}

QByteArray readOfficeZipMetadata(const QString &path, QByteArrayView name)
{
    const auto package = openOfficeZip(path);
    auto *entry = package ? findZipEntry(package.get(), name) : nullptr;
    if (!entry || archive_entry_filetype(entry) != AE_IFREG) {
        return {};
    }
    const auto length = archive_entry_size(entry);
    if (length <= 0 || length > 1024 * 1024) {
        return {};
    }
    QByteArray data(length, Qt::Uninitialized);
    if (archive_read_data(package.get(), data.data(), static_cast<size_t>(length)) != length) {
        return {};
    }
    return data;
}

QString officeDocumentPart(const QByteArray &relationships)
{
    QXmlStreamReader xml(relationships);
    constexpr auto ns = u"http://schemas.openxmlformats.org/package/2006/relationships";
    if (!xml.readNextStartElement() || xml.name() != u"Relationships" || xml.namespaceUri() != ns) {
        return {};
    }
    QString part;
    while (xml.readNextStartElement()) {
        if (xml.name() == u"Relationship" && xml.namespaceUri() == ns) {
            const auto attributes = xml.attributes();
            const auto type = attributes.value(u"Type");
            if (type == u"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument"
                || type == u"http://purl.oclc.org/ooxml/officeDocument/relationships/officeDocument") {
                const auto mode = attributes.value(u"TargetMode");
                const auto target = attributes.value(u"Target");
                const QUrl url(target.toString(), QUrl::StrictMode);
                if (!part.isEmpty() || (!mode.isEmpty() && mode != u"Internal") || !url.isValid() || !url.isRelative()
                    || target.startsWith(u"//") || url.hasQuery() || url.hasFragment() || url.path().isEmpty()) {
                    return {};
                }
                part = target.startsWith(u'/') ? target.toString() : u'/' + target.toString();
            }
        }
        xml.skipCurrentElement();
    }
    return xml.hasError() ? QString() : part;
}

QString officePartContentType(const QByteArray &types, QStringView part)
{
    QXmlStreamReader xml(types);
    constexpr auto ns = u"http://schemas.openxmlformats.org/package/2006/content-types";
    if (!xml.readNextStartElement() || xml.name() != u"Types" || xml.namespaceUri() != ns) {
        return {};
    }
    const auto dot = part.lastIndexOf(u'.');
    const auto extension = dot > part.lastIndexOf(u'/') ? part.sliced(dot + 1) : QStringView();
    QString defaultType;
    while (xml.readNextStartElement()) {
        if (xml.namespaceUri() == ns) {
            const auto attributes = xml.attributes();
            if (xml.name() == u"Override" && attributes.value(u"PartName").compare(part, Qt::CaseInsensitive) == 0) {
                return attributes.value(u"ContentType").toString();
            }
            if (xml.name() == u"Default" && !extension.isEmpty()
                && attributes.value(u"Extension").compare(extension, Qt::CaseInsensitive) == 0) {
                defaultType = attributes.value(u"ContentType").toString();
            }
        }
        xml.skipCurrentElement();
    }
    return xml.hasError() ? QString() : defaultType;
}
}

bool hasOfficePartOverride(const QString &path, QStringView contentType)
{
    const auto types = readOfficeZipMetadata(path, "[Content_Types].xml");
    QXmlStreamReader xml(types);
    if (!xml.readNextStartElement() || xml.name() != u"Types") {
        return false;
    }
    while (xml.readNextStartElement()) {
        if (xml.name() == u"Override" && xml.attributes().value(u"ContentType") == contentType) {
            return true;
        }
        xml.skipCurrentElement();
    }
    return false;
}

bool hasOfficeMainPart(const QString &path, QStringView contentType)
{
    // Match the root relationship to a real part before accepting an extension-wide Default.
    const auto part = officeDocumentPart(readOfficeZipMetadata(path, "_rels/.rels"));
    if (part.size() < 2 || officePartContentType(readOfficeZipMetadata(path, "[Content_Types].xml"), part) != contentType) {
        return false;
    }
    const auto package = openOfficeZip(path);
    auto *entry = package ? findZipEntry(package.get(), QStringView(part).sliced(1).toUtf8()) : nullptr;
    return entry && archive_entry_filetype(entry) == AE_IFREG;
}

bool looksLikeText(const QByteArray &prefix)
{
    if (prefix.startsWith("\xFF\xFE") || prefix.startsWith("\xFE\xFF") || prefix.startsWith(QByteArray::fromHex("0000feff"))) {
        return true;
    }
    if (prefix.contains('\0')) {
        return false;
    }
    qsizetype controls = 0;
    for (const unsigned char byte : prefix) {
        if (byte < 32 && byte != '\n' && byte != '\r' && byte != '\t' && byte != '\f') {
            ++controls;
        }
    }
    return controls <= prefix.size() / 100;
}
QJsonObject capabilities()
{
    QJsonArray backends;
    for (const auto &backend : backendRegistry()) {
        backends.append(QJsonObject{{"id", backend.id}, {"mimeTypes", QJsonArray::fromStringList(backend.mimeTypes)}});
    }
    QJsonArray imageKeys;
    for (const auto &format : QImageReader::supportedImageFormats()) {
        imageKeys.append(QString::fromLatin1(format));
    }
    KSyntaxHighlighting::Repository repository;
    QJsonArray demuxers;
    void *position = nullptr;
    while (const auto demuxer = av_demuxer_iterate(&position)) {
        demuxers.append(QString::fromLatin1(demuxer->name));
    }
    QJsonArray definitions;
    for (const auto &definition : repository.definitions()) {
        definitions.append(QJsonObject{{"name", definition.name()},
            {"fileNamePatterns", QJsonArray::fromStringList(definition.extensions())}});
    }
    return {{"backends", backends}, {"imageFormatKeys", imageKeys},
        {"additionalImageFormats", QJsonArray::fromStringList(additionalImageFormats())},
        {"syntaxDefinitions", definitions}, {"mediaDemuxers", demuxers},
        {"capabilityStatus", "Declared by the installed libraries. Per-file decoding can still fail."},
        {"epsRendering", epsRenderingAvailable()},
        {"externalDecoders", false}, {"network", false},
        {"inputLimitBytes", DefaultPreviewSizeLimit}, {"maxInputLimitBytes", PreviewSizeLimits.back()},
        {"protocol", ProtocolVersion}};
}
}
