// SPDX-License-Identifier: GPL-3.0-or-later
#include "textview.h"
#include <QFontDatabase>
#include <QScrollBar>
#include <QWheelEvent>
#include <KSyntaxHighlighting/Definition>
#include <KSyntaxHighlighting/SyntaxHighlighter>
#include <KSyntaxHighlighting/Theme>

namespace WinixPreview {
namespace {
constexpr qsizetype MaxTextPreviewBytes = 4 * 1024 * 1024;
constexpr qsizetype MaxHighlightedLineLength = 8192;

bool hasLongLine(QStringView content)
{
    qsizetype length = 0;
    for (const auto character : content) {
        if (character == u'\n') {
            length = 0;
        } else if (++length > MaxHighlightedLineLength) {
            return true;
        }
    }
    return false;
}
}

TextView::TextView(QWidget *parent)
    : QPlainTextEdit(parent)
    , m_highlighter(new KSyntaxHighlighting::SyntaxHighlighter(document()))
    , m_baseFont(QFontDatabase::systemFont(QFontDatabase::FixedFont))
{
    setObjectName(QStringLiteral("previewText"));
    setReadOnly(true);
    setFont(m_baseFont);
    setLineWrapMode(QPlainTextEdit::NoWrap);
}

void TextView::setPreview(qint64 chunks, const QString &fileName, bool highlight)
{
    m_chunks = qMax<qint64>(1, chunks);
    m_fileName = fileName;
    m_highlight = highlight;
}

void TextView::clearPreview()
{
    m_chunk = m_pendingChunk = -1;
    m_chunks = 1;
    m_fileName.clear();
    m_highlight = false;
    clear();
}

void TextView::requestFirstChunk()
{
    if (m_chunk < 0) {
        requestChunk(0);
    }
}

void TextView::moveChunk(int direction)
{
    if (m_chunk >= 0) {
        requestChunk(m_chunk + direction);
    }
}

void TextView::requestChunk(qint64 chunk)
{
    if (m_pendingChunk >= 0 || chunk < 0 || chunk >= m_chunks) {
        return;
    }
    m_pendingChunk = chunk;
    Q_EMIT chunkRequested(chunk);
}

bool TextView::supply(qint64 chunk, const QByteArray &payload)
{
    if (chunk < 0 || chunk != m_pendingChunk || payload.size() > MaxTextPreviewBytes) {
        return false;
    }
    const bool backwards = chunk < m_chunk;
    m_chunk = chunk;
    m_pendingChunk = -1;
    const QString content = QString::fromUtf8(payload);
    m_highlighter->setDefinition(m_highlight && !hasLongLine(content)
        ? m_repository.definitionForFileName(m_fileName) : KSyntaxHighlighting::Definition{});
    m_highlighter->setTheme(m_repository.defaultTheme(palette().base().color().lightness() < 128
        ? KSyntaxHighlighting::Repository::DarkTheme : KSyntaxHighlighting::Repository::LightTheme));
    setPlainText(content);
    if (backwards) {
        verticalScrollBar()->setValue(verticalScrollBar()->maximum());
    }
    Q_EMIT positionChanged();
    return true;
}

void TextView::changeZoom(double factor)
{
    m_zoom = qBound(0.5, m_zoom * factor, 3.0);
    auto font = m_baseFont;
    if (font.pointSizeF() > 0) {
        font.setPointSizeF(qMax(6.0, font.pointSizeF() * m_zoom));
    } else {
        font.setPixelSize(qMax(8, qRound(font.pixelSize() * m_zoom)));
    }
    setFont(font);
}

void TextView::resetZoom()
{
    m_zoom = 1;
    setFont(m_baseFont);
}

void TextView::wheelEvent(QWheelEvent *event)
{
    const auto bar = verticalScrollBar();
    if (event->angleDelta().y() < 0 && bar->value() == bar->maximum()) {
        moveChunk(1);
    } else if (event->angleDelta().y() > 0 && bar->value() == 0) {
        moveChunk(-1);
    } else {
        QPlainTextEdit::wheelEvent(event);
    }
}
}
