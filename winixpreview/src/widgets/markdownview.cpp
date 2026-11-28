// SPDX-License-Identifier: GPL-3.0-or-later
#include "markdownview.h"
#include <winixpreview/session.h>
#include <QAbstractTextDocumentLayout>
#include <QEvent>
#include <QFontDatabase>
#include <QHash>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextList>
#include <QTextTable>
#include <QWheelEvent>
#include <cmath>

namespace WinixPreview {
namespace {
class DisplayDocument final : public QTextDocument {
public:
    explicit DisplayDocument(QObject *parent) : QTextDocument(parent) {}
protected:
    QVariant loadResource(int, const QUrl &) override { return {}; }
};
QColor blend(const QColor &background, const QColor &text, int percent)
{
    const auto channel = [percent](int a, int b) { return (a * (100 - percent) + b * percent) / 100; };
    return {channel(background.red(), text.red()), channel(background.green(), text.green()), channel(background.blue(), text.blue())};
}
}
MarkdownView::MarkdownView(Session &session, QWidget *parent) : QTextEdit(parent), m_session(session)
{
    setObjectName(QStringLiteral("previewMarkdown"));
    setDocument(new DisplayDocument(this));
    setReadOnly(true);
    setUndoRedoEnabled(false);
    setAcceptRichText(false);
    setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    setFrameShape(QFrame::NoFrame);
    setLineWrapMode(QTextEdit::WidgetWidth);
    setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
}
void MarkdownView::requestDocument()
{
    if (m_model) { Q_EMIT contentAvailable(); return; }
    if (m_pending) { return; }
    m_pending = true;
    m_session.request({{"op", "markdown-document"}});
}
bool MarkdownView::supply(const QByteArray &payload)
{
    if (!m_pending) { return false; }
    auto model = Markdown::decode(payload);
    if (!model) { return false; }
    m_pending = false;
    m_model = std::move(model);
    rebuild();
    Q_EMIT contentAvailable();
    return true;
}
void MarkdownView::clearPreview()
{
    m_pending = false;
    m_model.reset();
    clear();
}
void MarkdownView::changeZoom(double factor)
{
    m_zoom = qBound(0.5, m_zoom * factor, 3.0);
    rebuild();
}
void MarkdownView::resetZoom()
{
    if (m_zoom != 1) { m_zoom = 1; rebuild(); }
}
void MarkdownView::changeEvent(QEvent *event)
{
    QTextEdit::changeEvent(event);
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::FontChange) { rebuild(); }
}
void MarkdownView::wheelEvent(QWheelEvent *event)
{
    const int delta = event->angleDelta().y();
    if (event->modifiers() == Qt::ControlModifier && delta) {
        changeZoom(std::pow(1.2, delta / static_cast<double>(QWheelEvent::DefaultDeltasPerStep)));
        event->accept();
        return;
    }
    QTextEdit::wheelEvent(event);
}
void MarkdownView::rebuild()
{
    if (!m_model || m_rebuilding) { return; }
    m_rebuilding = true;
    const auto oldCursor = textCursor();
    const int oldPosition = oldCursor.position(), oldAnchor = oldCursor.anchor();
    const int oldScroll = verticalScrollBar()->value();
    auto colors = palette();
    for (const auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        colors.setColor(group, QPalette::Base, colors.color(group, QPalette::Window));
    }
    viewport()->setPalette(colors);
    const auto text = colors.windowText().color();
    const auto background = colors.window().color();
    const auto shade = blend(background, text, 8);
    const auto border = blend(background, text, 30);
    auto bodyFont = font();
    bodyFont.setPointSizeF(11 * m_zoom);
    const auto codeFamily = QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
    auto doc = document();
    doc->clear();
    doc->setDefaultFont(bodyFont);
    doc->setDocumentMargin(12);
    QHash<int, QTextList *> lists;
    const auto renderBlock = [&](QTextCursor &cursor, const Markdown::Block &block, bool cell, bool header) {
        QTextBlockFormat format;
        format.setHeadingLevel(block.heading);
        format.setTopMargin(cell || block.code ? 0 : (block.heading ? 12 : 4) * m_zoom);
        format.setBottomMargin(cell || block.code ? 0 : 6 * m_zoom);
        format.setLeftMargin(18 * block.quote);
        format.setAlignment(block.alignment == 1 ? Qt::AlignHCenter : block.alignment == 2 ? Qt::AlignRight : Qt::AlignLeft);
        format.setMarker(static_cast<QTextBlockFormat::MarkerType>(block.marker));
        if (block.code) { format.setBackground(shade); }
        if (block.rule) {
            format.setProperty(QTextFormat::BlockTrailingHorizontalRulerWidth, QVariant::fromValue(QTextLength(QTextLength::PercentageLength, 100)));
        }
        cursor.setBlockFormat(format);
        if (block.list) {
            if (lists.contains(block.list)) { lists.value(block.list)->add(cursor.block()); }
            else {
                QTextListFormat list;
                list.setStyle(static_cast<QTextListFormat::Style>(block.style));
                list.setIndent(block.indent);
                list.setStart(block.start);
                lists.insert(block.list, cursor.createList(list));
            }
        }
        constexpr double factors[] = {1, 2, 1.6, 1.35, 1.15, 1.05, 1};
        QTextCharFormat base;
        base.setForeground(text);
        base.setFontPointSize(11 * m_zoom * factors[block.heading]);
        if (block.heading || header) { base.setFontWeight(QFont::Bold); }
        if (block.code) { base.setFontFamilies({codeFamily}); }
        cursor.setBlockCharFormat(base);
        for (const auto &run : block.runs) {
            auto character = base;
            if (run.flags & Markdown::Bold) { character.setFontWeight(QFont::Bold); }
            character.setFontItalic(run.flags & Markdown::Italic);
            character.setFontStrikeOut(run.flags & Markdown::Strike);
            character.setFontUnderline(run.flags & (Markdown::Underline | Markdown::Link));
            if (run.flags & Markdown::Link) { character.setForeground(colors.link()); }
            if (run.flags & Markdown::Code) {
                character.setFontFamilies({codeFamily});
                character.setBackground(shade);
            }
            cursor.insertText(run.text, character);
        }
    };
    QTextCursor cursor(doc);
    cursor.beginEditBlock();
    bool needsBlock = false;
    for (const auto &element : m_model->elements) {
        if (needsBlock) { cursor.insertBlock(QTextBlockFormat(), QTextCharFormat()); }
        if (const auto block = std::get_if<Markdown::Block>(&element)) {
            renderBlock(cursor, *block, false, false);
            needsBlock = true;
        } else {
            const auto &table = std::get<Markdown::Table>(element);
            QTextTableFormat format;
            format.setWidth(QTextLength(QTextLength::PercentageLength, 100));
            format.setCellPadding(5);
            format.setCellSpacing(0);
            format.setBorder(1);
            format.setBorderBrush(border);
            format.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
            format.setBorderCollapse(true);
            format.setHeaderRowCount(1);
            auto display = cursor.insertTable(static_cast<int>(table.rows.size()), table.columns, format);
            for (int row = 0; row < table.rows.size(); ++row) {
                for (int column = 0; column < table.columns; ++column) {
                    auto cell = display->cellAt(row, column);
                    auto cellFormat = cell.format().toTableCellFormat();
                    cellFormat.setBorder(1);
                    cellFormat.setBorderBrush(border);
                    cellFormat.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
                    if (row == 0) { cellFormat.setBackground(shade); }
                    auto content = cell.firstCursorPosition();
                    bool first = true;
                    for (const auto &block : table.rows.at(row).at(column)) {
                        if (!first) { content.insertBlock(); }
                        renderBlock(content, block, true, row == 0);
                        first = false;
                    }
                    // A cell's first block shares its character format with
                    // the cell marker. Apply cell brushes after block formats.
                    cell.setFormat(cellFormat);
                }
            }
            cursor = display->lastCursorPosition();
            cursor.movePosition(QTextCursor::NextBlock);
            needsBlock = false;
        }
    }
    cursor.endEditBlock();
    cursor.setPosition(qMin(oldAnchor, doc->characterCount() - 1));
    cursor.setPosition(qMin(oldPosition, doc->characterCount() - 1), QTextCursor::KeepAnchor);
    setTextCursor(cursor);
    doc->documentLayout()->documentSize();
    verticalScrollBar()->setValue(oldScroll);
    m_rebuilding = false;
}
}
