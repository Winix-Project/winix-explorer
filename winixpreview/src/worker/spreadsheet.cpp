// SPDX-License-Identifier: GPL-3.0-or-later
#include "backend.h"
#include "../spreadsheetprotocol.h"
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <cstdint>

extern "C" {
struct CalamineWorkbook;
struct CalamineSheetSize {
    std::uint32_t rows;
    std::uint32_t columns;
    bool rightToLeft;
};
using SheetCallback = void (*)(void *, const char *, std::size_t);
struct CalamineCellColors {
    std::uint32_t foreground;
    std::uint32_t background;
    std::uint32_t sourceForeground;
    std::uint32_t sourceBackground;
};
using CellCallback = void (*)(void *, std::uint32_t, std::uint32_t, const char *, std::size_t,
    std::uint32_t, const CalamineCellColors *);
CalamineWorkbook *winixpreview_calamine_open(bool legacy, void *context, SheetCallback sheet);
void winixpreview_calamine_close(CalamineWorkbook *workbook);
bool winixpreview_calamine_cells(const CalamineWorkbook *workbook, std::uint32_t sheet, std::uint32_t row,
    std::uint32_t column, CalamineSheetSize *size, void *context, CellCallback cell);
}

namespace WinixPreview {
namespace {
constexpr auto XlsMime = "application/vnd.ms-excel";
constexpr auto XlsxMime = "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet";
constexpr auto CompoundSignature = "\xD0\xCF\x11\xE0\xA1\xB1\x1A\xE1";

bool isSpreadsheet(const Input &input)
{
    const bool compound = input.prefix.startsWith(CompoundSignature);
    if (input.mime == XlsMime) {
        return compound;
    }
    return input.mime == XlsxMime && (compound || hasOfficeMainPart(input.path,
        u"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"));
}

void appendSheet(void *context, const char *text, std::size_t length)
{
    static_cast<QJsonArray *>(context)->append(QString::fromUtf8(text, static_cast<qsizetype>(length)));
}

struct RangeCells {
    QJsonArray cells;
    bool includeSourceColors;
};

void appendCell(void *context, std::uint32_t row, std::uint32_t column, const char *text, std::size_t length,
    std::uint32_t flags, const CalamineCellColors *colors)
{
    auto &range = *static_cast<RangeCells *>(context);
    if (!range.includeSourceColors && length == 0 && colors->background == 0) { return; }
    QJsonArray cell{static_cast<int>(row), static_cast<int>(column),
        QString::fromUtf8(text, static_cast<qsizetype>(length)), static_cast<int>(flags),
        static_cast<qint64>(colors->foreground), static_cast<qint64>(colors->background)};
    if (range.includeSourceColors) {
        cell.append(static_cast<qint64>(colors->sourceForeground));
        cell.append(static_cast<qint64>(colors->sourceBackground));
    }
    range.cells.append(cell);
}

class SpreadsheetBackend final : public Backend {
public:
    QJsonObject open(const Input &input) override
    {
        const bool legacy = input.mime == XlsMime;
        const qint64 limitMiB = legacy ? 64 : 128;
        if (QFileInfo(input.path).size() > limitMiB * 1024 * 1024) {
            return {{"error", QStringLiteral("The spreadsheet exceeds the %1 MiB preview limit.").arg(limitMiB)}};
        }
        QJsonArray sheets;
        m_workbook.reset(winixpreview_calamine_open(legacy, &sheets, appendSheet));
        if (!m_workbook || sheets.isEmpty()) {
            return {{"error", "The spreadsheet is damaged, protected or has no supported visible worksheets."}};
        }
        m_sheets = static_cast<int>(sheets.size());
        return {{"kind", "spreadsheet"}, {"backend", "calamine"}, {"sheets", sheets}};
    }

    Message handle(const QJsonObject &request) override
    {
        const int sheet = request.value("sheet").toInt(-1);
        const int row = request.value("row").toInt(-1);
        const int column = request.value("column").toInt(-1);
        const auto sourceColors = request.value("sourceColors");
        if (request.value("op") != "spreadsheet-cells" || !m_workbook
            || sheet < 0 || sheet >= m_sheets || !Spreadsheet::validTile(row, column)
            || (!sourceColors.isUndefined() && !sourceColors.isBool())) {
            return errorMessage(QStringLiteral("Invalid spreadsheet range."));
        }

        RangeCells range{{}, sourceColors.toBool()};
        CalamineSheetSize size{};
        if (!winixpreview_calamine_cells(m_workbook.get(), static_cast<std::uint32_t>(sheet),
                static_cast<std::uint32_t>(row), static_cast<std::uint32_t>(column), &size, &range, appendCell)) {
            return errorMessage(QStringLiteral("The worksheet could not be read."));
        }
        const QByteArray payload = QJsonDocument(range.cells).toJson(QJsonDocument::Compact);
        if (payload.size() > Spreadsheet::MaxTileBytes) {
            return errorMessage(QStringLiteral("The spreadsheet range exceeds its output limit."));
        }
        return {{{"sheet", sheet}, {"row", row}, {"column", column}, {"rows", static_cast<int>(size.rows)},
                    {"columns", static_cast<int>(size.columns)}, {"rightToLeft", size.rightToLeft}}, payload};
    }

private:
    std::unique_ptr<CalamineWorkbook, decltype(&winixpreview_calamine_close)> m_workbook{nullptr, winixpreview_calamine_close};
    int m_sheets = 0;
};
}

BackendDescriptor spreadsheetBackend()
{
    return {"calamine", {XlsMime, XlsxMime}, isSpreadsheet, [] { return std::make_unique<SpreadsheetBackend>(); }};
}
}
