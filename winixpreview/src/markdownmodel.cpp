// SPDX-License-Identifier: GPL-3.0-or-later
#include "markdownmodel.h"
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <cmath>

namespace WinixPreview::Markdown {
namespace {
bool keys(const QJsonObject &object, std::initializer_list<const char *> names)
{
    if (object.size() != static_cast<qsizetype>(names.size())) { return false; }
    for (const auto name : names) { if (!object.contains(QLatin1String(name))) { return false; } }
    return true;
}
bool integer(const QJsonValue &value, int low, int high, int &result)
{
    if (!value.isDouble()) { return false; }
    const auto number = value.toDouble();
    if (!std::isfinite(number) || number < low || number > high || std::floor(number) != number) { return false; }
    result = static_cast<int>(number);
    return true;
}
struct Budget {
    int blocks = 0, runs = 0, cells = 0, scope = 0, nextScope = 1;
    qsizetype lines = 0;
    qsizetype textBytes = 0;
    QHash<int, QList<int>> lists;
};
bool block(const QJsonValue &value, Block &result, Budget &budget)
{
    if (!value.isObject() || ++budget.blocks > MaxBlocks || ++budget.lines > MaxBlocks) { return false; }
    const auto object = value.toObject();
    if (!keys(object, {"type", "runs", "heading", "quote", "align", "list", "style", "indent", "start", "marker", "code", "rule"})
        || object.value("type") != "block" || !object.value("runs").isArray()
        || !object.value("code").isBool() || !object.value("rule").isBool()
        || !integer(object.value("heading"), 0, 6, result.heading)
        || !integer(object.value("quote"), 0, MaxIndent, result.quote)
        || !integer(object.value("align"), 0, 2, result.alignment)
        || !integer(object.value("list"), 0, MaxBlocks, result.list)
        || !integer(object.value("style"), -4, 0, result.style)
        || !integer(object.value("indent"), 0, MaxIndent, result.indent)
        || !integer(object.value("start"), 1, 1000000, result.start)
        || !integer(object.value("marker"), 0, 2, result.marker)) { return false; }
    result.code = object.value("code").toBool();
    result.rule = object.value("rule").toBool();
    if (result.list == 0) {
        if (result.style || result.indent || result.marker || result.start != 1) { return false; }
    } else {
        if (!result.style || !result.indent) { return false; }
        const QList<int> spec{result.style, result.indent, result.start, budget.scope};
        if (budget.lists.contains(result.list) && budget.lists.value(result.list) != spec) { return false; }
        budget.lists.insert(result.list, spec);
    }
    qsizetype characters = 0;
    for (const auto &entry : object.value("runs").toArray()) {
        if (!entry.isArray() || ++budget.runs > MaxRuns) { return false; }
        const auto pair = entry.toArray();
        Run run;
        if (pair.size() != 2 || !pair.first().isString() || !integer(pair.at(1), 0, AllRunFlags, run.flags)) { return false; }
        run.text = pair.first().toString();
        characters += run.text.size();
        budget.textBytes += run.text.toUtf8().size();
        budget.lines += run.text.count(QChar::LineSeparator);
        if (characters > MaxBlockCharacters || budget.textBytes > MaxTextBytes || budget.lines > MaxBlocks
            || run.text.contains(QChar::Null) || run.text.contains(QChar::ObjectReplacementCharacter)
            || run.text.contains(QChar::ParagraphSeparator) || run.text.contains(u'\n') || run.text.contains(u'\r')) { return false; }
        result.runs.append(std::move(run));
    }
    return true;
}
bool table(const QJsonObject &object, Table &result, Budget &budget)
{
    if (!keys(object, {"type", "columns", "rows"}) || !object.value("rows").isArray()
        || !integer(object.value("columns"), 1, MaxColumns, result.columns)) { return false; }
    const auto rows = object.value("rows").toArray();
    if (rows.isEmpty() || rows.size() > MaxCells / result.columns) { return false; }
    budget.cells += static_cast<int>(rows.size()) * result.columns;
    if (budget.cells > MaxCells) { return false; }
    const int parentScope = budget.scope;
    for (const auto &rowValue : rows) {
        if (!rowValue.isArray() || rowValue.toArray().size() != result.columns) { return false; }
        QList<QList<Block>> row;
        for (const auto &cellValue : rowValue.toArray()) {
            if (!cellValue.isArray() || cellValue.toArray().isEmpty()) { return false; }
            budget.scope = budget.nextScope++;
            QList<Block> cell;
            for (const auto &entry : cellValue.toArray()) {
                Block content;
                if (!block(entry, content, budget)) { return false; }
                cell.append(std::move(content));
            }
            row.append(std::move(cell));
        }
        result.rows.append(std::move(row));
    }
    budget.scope = parentScope;
    return true;
}
}
std::optional<Document> decode(const QByteArray &payload)
{
    if (payload.isEmpty() || payload.size() > MaxModelBytes) { return {}; }
    QJsonParseError error;
    const auto json = QJsonDocument::fromJson(payload, &error);
    if (error.error != QJsonParseError::NoError || !json.isObject()) { return {}; }
    const auto root = json.object();
    int version = 0;
    if (!keys(root, {"version", "elements"}) || !integer(root.value("version"), ModelVersion, ModelVersion, version)
        || !root.value("elements").isArray()) { return {}; }
    Document result;
    Budget budget;
    const auto elements = root.value("elements").toArray();
    if (elements.size() > MaxBlocks) { return {}; }
    for (const auto &value : elements) {
        if (!value.isObject()) { return {}; }
        const auto object = value.toObject();
        if (object.value("type") == "block") {
            Block content;
            if (!block(value, content, budget)) { return {}; }
            result.elements.append(std::move(content));
        } else if (object.value("type") == "table") {
            Table content;
            if (!table(object, content, budget)) { return {}; }
            result.elements.append(std::move(content));
        } else { return {}; }
    }
    return result;
}
}
