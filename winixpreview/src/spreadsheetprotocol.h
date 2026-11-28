// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QtTypes>

namespace WinixPreview::Spreadsheet {
constexpr int TileRows = 32;
constexpr int TileColumns = 16;
constexpr int MaxRows = 1048576;
constexpr int MaxColumns = 16384;
constexpr int MaxSheets = 512;
constexpr int MaxCellBytes = 512;
constexpr qsizetype MaxTileBytes = 2 * 1024 * 1024;

enum CellFlag : int {
    Bold = 1,
    Italic = 2,
    AlignLeft = 4,
    AlignRight = 8,
    AlignCenter = 16,
};
constexpr int AllFlags = Bold | Italic | AlignLeft | AlignRight | AlignCenter;

constexpr bool validTile(int row, int column)
{
    return row >= 0 && row < MaxRows && row % TileRows == 0
        && column >= 0 && column < MaxColumns && column % TileColumns == 0;
}
}
