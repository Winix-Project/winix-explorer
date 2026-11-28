// SPDX-License-Identifier: GPL-3.0-or-later
#include "backend.h"
#include "rendering.h"
#include "../markdownmodel.h"
#include <QAbstractTextDocumentLayout>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMap>
#include <QPainter>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextList>
#include <QTextTable>

namespace WinixPreview {
namespace {
constexpr qint64 MaxMarkdownBytes = 2 * 1024 * 1024;

QColor paletteColor(const QJsonObject &palette, const char *key, const QColor &fallback)
{
    const auto name = palette.value(QLatin1String(key)).toString();
    const QColor color(name);
    return name.size() == 7 && name.startsWith(QLatin1Char('#')) && color.isValid() ? color : fallback;
}
QColor blend(const QColor &background, const QColor &text, int percent)
{
    const auto channel = [percent](int base, int foreground) { return (base * (100 - percent) + foreground * percent) / 100; };
    return {channel(background.red(), text.red()), channel(background.green(), text.green()),
        channel(background.blue(), text.blue())};
}
void styleTables(QTextFrame *frame, const QColor &border, const QColor &header)
{
    for (auto child : frame->childFrames()) {
        if (auto table = qobject_cast<QTextTable *>(child)) {
            auto format = table->format();
            format.setBorderBrush(border);
            format.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
            format.setHeaderRowCount(1);
            table->setFormat(format);
            for (int row = 0; row < table->rows(); ++row) {
                for (int column = 0; column < table->columns(); ++column) {
                    auto cell = table->cellAt(row, column);
                    auto cellFormat = cell.format().toTableCellFormat();
                    cellFormat.setBorderBrush(border);
                    cellFormat.setBorder(0.5);
                    cellFormat.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
                    if (row < format.headerRowCount()) {
                        cellFormat.setBackground(header);
                        auto cursor = cell.firstCursorPosition();
                        // Qt's Markdown importer can leave an empty paragraph
                        // before the first header, displacing it by one line.
                        if (cursor.block().text().isEmpty() && cursor.position() < cell.lastCursorPosition().position()) {
                            cursor.deleteChar();
                        }
                        cursor = cell.firstCursorPosition();
                        cursor.setPosition(cell.lastCursorPosition().position(), QTextCursor::KeepAnchor);
                        QTextCharFormat emphasis;
                        emphasis.setFontWeight(QFont::Bold);
                        cursor.mergeCharFormat(emphasis);
                    }
                    cell.setFormat(cellFormat);
                    for (auto block = cell.firstCursorPosition().block(); block.isValid()
                         && block.position() <= cell.lastCursorPosition().position(); block = block.next()) {
                        auto blockFormat = block.blockFormat();
                        blockFormat.setTopMargin(0);
                        blockFormat.setBottomMargin(0);
                        QTextCursor(block).setBlockFormat(blockFormat);
                    }
                }
            }
        }
        styleTables(child, border, header);
    }
}

class ModelWriter {
public:
    QByteArray write(QTextDocument &document)
    {
        QJsonArray elements;
        for (auto it = document.rootFrame()->begin(); !it.atEnd(); ++it) {
            if (auto frame = it.currentFrame()) {
                const auto table = qobject_cast<QTextTable *>(frame);
                if (!table || table->columns() > Markdown::MaxColumns
                    || table->rows() > Markdown::MaxCells / qMax(1, table->columns())) { return {}; }
                QJsonArray rows;
                for (int row = 0; row < table->rows(); ++row) {
                    QJsonArray cells;
                    for (int column = 0; column < table->columns(); ++column) {
                        if (++m_cells > Markdown::MaxCells) { return {}; }
                        const auto cell = table->cellAt(row, column);
                        QJsonArray blocks;
                        for (auto content = cell.firstCursorPosition().block(); content.isValid()
                             && content.position() <= cell.lastCursorPosition().position(); content = content.next()) {
                            const auto entry = block(content);
                            if (entry.isEmpty()) { return {}; }
                            blocks.append(entry);
                        }
                        cells.append(blocks);
                    }
                    rows.append(cells);
                }
                elements.append(QJsonObject{{"type", "table"}, {"columns", table->columns()}, {"rows", rows}});
            } else if (it.currentBlock().isValid()) {
                const auto entry = block(it.currentBlock());
                if (entry.isEmpty()) { return {}; }
                elements.append(entry);
            }
        }
        const auto payload = QJsonDocument(QJsonObject{{"version", Markdown::ModelVersion}, {"elements", elements}}).toJson(QJsonDocument::Compact);
        return Markdown::decode(payload) ? payload : QByteArray();
    }
private:
    QJsonObject block(const QTextBlock &block)
    {
        if (++m_blocks > Markdown::MaxBlocks || block.length() > Markdown::MaxBlockCharacters + 1) { return {}; }
        const auto format = block.blockFormat();
        int listId = 0, style = 0, indent = 0, start = 1;
        if (const auto list = block.textList()) {
            if (!m_lists.contains(list)) { m_lists.insert(list, static_cast<int>(m_lists.size()) + 1); }
            listId = m_lists.value(list);
            const auto listFormat = list->format();
            style = static_cast<int>(listFormat.style());
            indent = listFormat.indent();
            start = qMax(1, listFormat.start());
        }
        QJsonArray runs;
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            if (++m_runs > Markdown::MaxRuns) { return {}; }
            const auto fragment = it.fragment();
            const auto character = fragment.charFormat();
            auto text = fragment.text();
            if (character.isImageFormat()) {
                text = character.stringProperty(QTextFormat::ImageAltText);
                if (text.isEmpty()) { text = QStringLiteral("[Image]"); }
            }
            text.replace(QChar::ObjectReplacementCharacter, QChar::ReplacementCharacter);
            text.replace(QChar::Null, QChar::ReplacementCharacter);
            int flags = 0;
            if (character.fontWeight() >= QFont::DemiBold) { flags |= Markdown::Bold; }
            if (character.fontItalic()) { flags |= Markdown::Italic; }
            if (character.fontStrikeOut()) { flags |= Markdown::Strike; }
            if (character.fontFixedPitch()) { flags |= Markdown::Code; }
            if (character.isAnchor()) { flags |= Markdown::Link; }
            if (character.fontUnderline()) { flags |= Markdown::Underline; }
            runs.append(QJsonArray{text, flags});
        }
        const int alignment = format.alignment().testFlag(Qt::AlignHCenter) ? 1
            : format.alignment().testFlag(Qt::AlignRight) ? 2 : 0;
        return {{"type", "block"}, {"runs", runs}, {"heading", format.headingLevel()},
            {"quote", format.intProperty(QTextFormat::BlockQuoteLevel)}, {"align", alignment},
            {"list", listId}, {"style", style}, {"indent", indent}, {"start", start},
            {"marker", listId ? static_cast<int>(format.marker()) : 0},
            {"code", format.nonBreakableLines()}, {"rule", format.hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth)}};
    }
    int m_blocks = 0, m_runs = 0, m_cells = 0;
    QMap<const QTextList *, int> m_lists;
};

class SafeDocument final : public QTextDocument {
protected:
    QVariant loadResource(int, const QUrl &) override { return {}; }
};
class MarkdownBackend final : public Backend {
public:
    QJsonObject open(const Input &input) override
    {
        QFile file(input.path);
        if (!file.open(QIODevice::ReadOnly) || file.size() > MaxMarkdownBytes) {
            return {{"error", "Formatted Markdown has a 2 MiB limit. Open it as source text."}};
        }
        const auto bytes = file.read(MaxMarkdownBytes + 1);
        if (bytes.size() > MaxMarkdownBytes) {
            return {{"error", "Formatted Markdown has a 2 MiB limit. Open it as source text."}};
        }
        if (file.error() != QFileDevice::NoError) {
            return {{"error", "The Markdown file could not be read."}};
        }
        m_document.setDefaultFont(QFont(QStringLiteral("sans-serif"), 11));
        m_document.setMarkdown(QString::fromUtf8(bytes),
            QTextDocument::MarkdownFeatures(QTextDocument::MarkdownDialectGitHub) | QTextDocument::MarkdownNoHTML);
        m_document.setPageSize(QSizeF(700, 990));
        applyPalette({});
        m_source = textBackend().create();
        const auto source = m_source->open(input);
        m_model = ModelWriter().write(m_document);
        if (m_model.isEmpty()) {
            auto fallback = source;
            fallback.insert("formattedFallbackReason", QStringLiteral("Formatted Markdown exceeds its text or structure limits."));
            return fallback;
        }
        m_pages = qBound(1, m_document.pageCount(), 10000);
        auto metadata = pageMetadata(m_pages, m_document.pageSize(), QStringLiteral("markdown"));
        metadata.insert("sourceAvailable", true);
        metadata.insert("formattedTextVersion", Markdown::ModelVersion);
        metadata.insert("sourceChunks", source.value("chunks"));
        return metadata;
    }
    Message handle(const QJsonObject &request) override
    {
        if (request.value("op") == "text") {
            return m_source->handle(request);
        }
        if (request.value("op") == "markdown-document") {
            if (m_model.isEmpty()) { return errorMessage(QStringLiteral("Formatted Markdown is unavailable.")); }
            return {{{"format", "markdown-model"}, {"modelVersion", Markdown::ModelVersion}}, m_model};
        }
        const int page = request.value("page").toInt(-1);
        if (request.value("op") != "render" || page < 0 || page >= m_pages) {
            return errorMessage(QStringLiteral("Invalid Markdown page."));
        }
        const auto size = boundedRenderSize(m_document.pageSize(), request);
        const auto colors = request.value("markdownPalette").toObject();
        applyPalette(colors);
        const int width = size.width();
        const double scale = width / 700.0;
        QImage image(size, QImage::Format_RGBA8888);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
        painter.scale(scale, scale);
        painter.translate(0, -page * 990);
        QAbstractTextDocumentLayout::PaintContext context;
        context.palette = m_paintPalette;
        context.clip = QRectF(0, page * 990, 700, 990);
        m_document.documentLayout()->draw(&painter, context);
        auto response = imageMessage(image, page);
        response.header.insert("markdownPalette", colors);
        return response;
    }
private:
    void applyPalette(const QJsonObject &colors)
    {
        if (m_paletteApplied && m_colors == colors) { return; }
        m_colors = colors;
        m_paletteApplied = true;
        const auto background = paletteColor(colors, "background", QColor(QStringLiteral("#eff0f1")));
        const auto text = paletteColor(colors, "text", QColor(QStringLiteral("#232629")));
        const auto link = paletteColor(colors, "link", QColor(QStringLiteral("#0066cc")));
        const auto codeBackground = blend(background, text, 8);
        m_paintPalette.setColor(QPalette::Text, text);
        m_paintPalette.setColor(QPalette::WindowText, text);
        m_paintPalette.setColor(QPalette::Link, link);

        // The Markdown importer gives links an explicit blue brush and ignores
        // HTML stylesheets. Override only presentation colors, retaining its
        // fonts, emphasis, lists and layout. HTML and external resources stay disabled.
        for (auto block = m_document.begin(); block.isValid(); block = block.next()) {
            QTextCursor cursor(block);
            auto blockFormat = block.blockFormat();
            if (blockFormat.nonBreakableLines()) {
                blockFormat.setBackground(codeBackground);
                cursor.setBlockFormat(blockFormat);
            }
            QList<QPair<QTextCursor, QTextCharFormat>> changes;
            for (auto it = block.begin(); !it.atEnd(); ++it) {
                const auto fragment = it.fragment();
                const auto original = fragment.charFormat();
                QTextCharFormat format;
                if (original.isAnchor()) { format.setForeground(link); }
                if (original.fontFixedPitch() && !blockFormat.nonBreakableLines()) {
                    format.setBackground(codeBackground);
                }
                if (format.isEmpty()) { continue; }
                QTextCursor span(&m_document);
                span.setPosition(fragment.position());
                span.setPosition(fragment.position() + fragment.length(), QTextCursor::KeepAnchor);
                changes.append({span, format});
            }
            for (auto &change : changes) { change.first.mergeCharFormat(change.second); }
        }
        styleTables(m_document.rootFrame(), blend(background, text, 30), codeBackground);
    }
    SafeDocument m_document;
    QByteArray m_model;
    QJsonObject m_colors;
    QPalette m_paintPalette;
    bool m_paletteApplied = false;
    std::unique_ptr<Backend> m_source;
    int m_pages = 1;
};
}
BackendDescriptor markdownBackend()
{
    return {"markdown", {"text/markdown"}, [](const Input &i) {
            return (i.name.endsWith(".md", Qt::CaseInsensitive) || i.name.endsWith(".markdown", Qt::CaseInsensitive))
                && looksLikeText(i.prefix) && QFileInfo(i.path).size() <= MaxMarkdownBytes;
        }, [] { return std::make_unique<MarkdownBackend>(); }};
}
}
