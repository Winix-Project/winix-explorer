// SPDX-License-Identifier: GPL-3.0-or-later
#include <winixpreview/session.h>
#include <winixpreview/settings.h>
#include "../spreadsheetprotocol.h"
#include "../markdownmodel.h"
#include <QCoreApplication>
#include <QCommandLineParser>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTextStream>
#include <QTimer>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("winixpreview-inspect"));
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Inspect through the same sandbox used by the preview widget"));
    parser.addHelpOption();
    parser.addOption({QStringLiteral("capabilities"), QStringLiteral("Report available backend and decoder declarations")});
    parser.addOption({QStringLiteral("formatted"), QStringLiteral("Read a bounded formatted Markdown document model")});
    parser.addOption({QStringLiteral("page"), QStringLiteral("Render a zero-based page"), QStringLiteral("number")});
    parser.addOption({QStringLiteral("chunk"), QStringLiteral("Read a zero-based text/binary block"), QStringLiteral("number"), QStringLiteral("0")});
    parser.addOption({QStringLiteral("sheet"), QStringLiteral("Read a zero-based worksheet"), QStringLiteral("number"), QStringLiteral("0")});
    parser.addOption({QStringLiteral("row"), QStringLiteral("Zero-based row within the requested spreadsheet tile"), QStringLiteral("number"), QStringLiteral("0")});
    parser.addOption({QStringLiteral("column"), QStringLiteral("Zero-based column within the requested spreadsheet tile"), QStringLiteral("number"), QStringLiteral("0")});
    parser.addOption({QStringLiteral("output"), QStringLiteral("Save the requested page as PNG"), QStringLiteral("path")});
    parser.addOption({QStringLiteral("width"), QStringLiteral("Physical page width; bounded by the pixel budget"), QStringLiteral("pixels"), QStringLiteral("1000")});
    parser.addOption({QStringLiteral("video-preview"), QStringLiteral("Override video preview: single-frame, frame-sequence or playback (metadata)"), QStringLiteral("mode")});
    parser.addOption({QStringLiteral("thumbnail-policy"), QStringLiteral("Single-frame selection: exact-position, ffmpegthumbs or totem"), QStringLiteral("provider"), QStringLiteral("exact-position")});
    parser.addPositionalArgument(QStringLiteral("file"), QStringLiteral("Input file"));
    parser.process(app);
    auto options = WinixPreview::Settings::instance()->options();
    // The inspector retains its still-image and audio-metadata behavior.
    if (options.videoPreviewMode == WinixPreview::VideoPreviewMode::Playback) {
        options.videoPreviewMode = WinixPreview::VideoPreviewMode::FrameSequence;
    }
    if (parser.isSet("video-preview")) {
        const auto parsed = WinixPreview::PreviewOptions::fromJson({{"videoPreviewMode", parser.value("video-preview")}});
        if (!parsed) {
            QTextStream(stderr) << "Invalid --video-preview mode. Use single-frame, frame-sequence or playback." << Qt::endl;
            return 2;
        }
        options.videoPreviewMode = parsed->videoPreviewMode;
    }
    WinixPreview::Session session;
    const auto thumbnailPolicy = WinixPreview::VideoThumbnailPolicy::fromJson({{"provider", parser.value("thumbnail-policy")}});
    if (!thumbnailPolicy) {
        QTextStream(stderr) << "Invalid --thumbnail-policy." << Qt::endl;
        return 2;
    }
    session.setVideoThumbnailPolicy(*thumbnailPolicy);
    QJsonObject result;
    QObject::connect(&session, &WinixPreview::Session::failed, &app, [&](const QString &error) {
        QTextStream(stderr) << error << Qt::endl;
        app.exit(1);
    });
    QObject::connect(&session, &WinixPreview::Session::capabilities, &app, [&](const QJsonObject &data) {
        QTextStream(stdout) << QJsonDocument(data).toJson();
        session.cancel();
        app.quit();
    });
    QObject::connect(&session, &WinixPreview::Session::ready, &app, [&](const QJsonObject &data) {
        result = data;
        if (parser.isSet("formatted")) {
            if (data.value("formattedTextVersion").toInt() != WinixPreview::Markdown::ModelVersion) {
                QTextStream(stderr) << "Formatted Markdown is unavailable for this file." << Qt::endl;
                app.exit(2);
                return;
            }
            session.request({{"op", "markdown-document"}});
        } else if (parser.isSet("page")) {
            session.request({{"op", "render"}, {"page", parser.value("page").toInt()}, {"width", parser.value("width").toInt()}});
        } else if (data.value("kind") == "spreadsheet") {
            using namespace WinixPreview::Spreadsheet;
            bool sheetOk = false, rowOk = false, columnOk = false;
            const int sheet = parser.value("sheet").toInt(&sheetOk);
            const int row = parser.value("row").toInt(&rowOk);
            const int column = parser.value("column").toInt(&columnOk);
            if (!sheetOk || !rowOk || !columnOk || sheet < 0 || sheet >= data.value("sheets").toArray().size()
                || row < 0 || row >= MaxRows || column < 0 || column >= MaxColumns) {
                QTextStream(stderr) << "Invalid spreadsheet coordinates." << Qt::endl;
                session.cancel();
                app.exit(2);
                return;
            }
            session.request({{"op", "spreadsheet-cells"}, {"sheet", sheet},
                {"row", row / TileRows * TileRows}, {"column", column / TileColumns * TileColumns}});
        } else if (data.value("kind") == "text") {
            session.request({{"op", "text"}, {"chunk", parser.value("chunk").toLongLong()}});
        } else {
            QTextStream(stdout) << QJsonDocument(result).toJson();
            session.cancel();
            app.quit();
        }
    });
    QObject::connect(&session, &WinixPreview::Session::reply, &app, [&](const QJsonObject &header, const QByteArray &payload) {
        if (header.value("pageError").isString()) {
            QTextStream(stderr) << header.value("pageError").toString() << Qt::endl;
            session.cancel();
            app.exit(1);
            return;
        }
        if (header.value("op") == "markdown-document") {
            if (header.value("format") != "markdown-model"
                || header.value("modelVersion").toInt() != WinixPreview::Markdown::ModelVersion
                || !WinixPreview::Markdown::decode(payload)) { app.exit(2); return; }
            result.insert("document", QJsonDocument::fromJson(payload).object());
        } else if (header.value("op") == "text") {
            result.insert("text", QString::fromUtf8(payload));
            result.insert("chunk", header.value("chunk"));
        } else if (header.value("op") == "spreadsheet-cells") {
            const auto cells = QJsonDocument::fromJson(payload);
            if (payload.size() > WinixPreview::Spreadsheet::MaxTileBytes || !cells.isArray()) {
                session.cancel();
                app.exit(2);
                return;
            }
            auto range = header;
            range.insert("cells", cells.array());
            result.insert("range", range);
        } else {
            const int width = header.value("width").toInt();
            const int height = header.value("height").toInt();
            if (!WinixPreview::validRenderSize(width, height)
                || static_cast<qint64>(width) * height * 4 != payload.size()) {
                app.exit(2);
                return;
            }
            result.insert("render", header);
            if (parser.isSet("output")) {
                const QImage image(reinterpret_cast<const uchar *>(payload.constData()), width, height, QImage::Format_RGBA8888);
                if (!image.save(parser.value("output"), "PNG")) {
                    app.exit(2);
                    return;
                }
            }
        }
        QTextStream(stdout) << QJsonDocument(result).toJson();
        session.cancel();
        app.quit();
    });
    QTimer::singleShot(0, &app, [&] {
        if (parser.isSet("capabilities")) {
            session.queryCapabilities();
        } else if (!parser.positionalArguments().isEmpty()) {
            session.open(QUrl::fromLocalFile(QFileInfo(parser.positionalArguments().first()).absoluteFilePath()), options);
        } else {
            parser.showHelp(2);
        }
    });
    return app.exec();
}
