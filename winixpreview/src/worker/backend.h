// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <winixpreview/protocol.h>
#include <winixpreview/options.h>
#include <QImage>
#include <QSizeF>
#include <QJsonObject>
#include <QString>
#include <functional>
#include <memory>

namespace WinixPreview {
constexpr qint64 TextChunkBytes = 128 * 1024;
struct Input {
    QString path;
    QString name;
    QString mime;
    QByteArray prefix;
    PreviewOptions options;
    VideoThumbnailPolicy thumbnailPolicy;
};
class Backend {
public:
    virtual ~Backend() = default;
    virtual QJsonObject open(const Input &input) = 0;
    virtual Message handle(const QJsonObject &request) = 0;
};
struct BackendDescriptor {
    QString id;
    QStringList mimeTypes;
    std::function<bool(const Input &)> matches;
    std::function<std::unique_ptr<Backend>()> create;
};
QList<BackendDescriptor> backendRegistry();
int requestedWidth(const QJsonObject &request);
QJsonObject pageMetadata(int count, QSizeF size, const QString &backend);
BackendDescriptor textBackend();
BackendDescriptor imageBackend();
BackendDescriptor epsBackend();
bool epsRenderingAvailable();
BackendDescriptor pdfBackend();
BackendDescriptor docbossBackend();
BackendDescriptor powerpointBackend();
BackendDescriptor spreadsheetBackend();
BackendDescriptor markdownBackend();
BackendDescriptor archiveBackend();
BackendDescriptor fontBackend();
BackendDescriptor hexBackend();

BackendDescriptor ebookBackend();
BackendDescriptor comicBackend();
BackendDescriptor mediaBackend();
BackendDescriptor magickBackend();
QStringList additionalImageFormats();
QJsonObject capabilities();
Message imageMessage(const QImage &image, int page);
Message errorMessage(const QString &message);
bool hasOfficePartOverride(const QString &path, QStringView contentType);
bool hasOfficeMainPart(const QString &path, QStringView contentType);
bool looksLikeText(const QByteArray &prefix);
}
