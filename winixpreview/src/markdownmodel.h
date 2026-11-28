// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QByteArray>
#include <QList>
#include <QString>
#include <optional>
#include <variant>

namespace WinixPreview::Markdown {
constexpr int ModelVersion = 1;
constexpr qsizetype MaxModelBytes = 8 * 1024 * 1024;
constexpr qsizetype MaxTextBytes = 2 * 1024 * 1024;
constexpr int MaxBlocks = 16384;
constexpr int MaxRuns = 65536;
constexpr int MaxBlockCharacters = 32768;
constexpr int MaxCells = 4096;
constexpr int MaxColumns = 64;
constexpr int MaxIndent = 8;
enum RunFlag { Bold = 1, Italic = 2, Strike = 4, Code = 8, Link = 16, Underline = 32 };
constexpr int AllRunFlags = Bold | Italic | Strike | Code | Link | Underline;
struct Run { QString text; int flags = 0; };
struct Block {
    QList<Run> runs;
    int heading = 0, quote = 0, alignment = 0;
    int list = 0, style = 0, indent = 0, start = 1, marker = 0;
    bool code = false, rule = false;
};
struct Table { int columns = 0; QList<QList<QList<Block>>> rows; };
struct Document { QList<std::variant<Block, Table>> elements; };
// Validate the complete versioned model before exposing any of it to a widget.
// No HTML, resource locations, font names or arbitrary QTextFormat properties.
std::optional<Document> decode(const QByteArray &payload);
}
