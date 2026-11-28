// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QCoreApplication>
#include <QLocale>
#include <algorithm>
#include <array>

namespace WinixPreview {
inline constexpr qint64 MiB = 1024LL * 1024;
inline constexpr std::array<qint64, 8> PreviewSizeLimits{
    64 * MiB, 128 * MiB, 256 * MiB, 512 * MiB, 1024 * MiB, 2048 * MiB, 4096 * MiB, 8192 * MiB,
};
inline constexpr qint64 DefaultPreviewSizeLimit = 1024 * MiB;

constexpr bool isPreviewSizeLimit(qint64 bytes)
{
    return std::ranges::find(PreviewSizeLimits, bytes) != PreviewSizeLimits.end();
}

inline QString formatPreviewSize(qint64 bytes)
{
    return QLocale().formattedDataSize(bytes, 0, QLocale::DataSizeIecFormat);
}

inline QString previewSizeLimitError(qint64 bytes)
{
    return QCoreApplication::translate("WinixPreview", "File exceeds the %1 input limit.")
        .arg(formatPreviewSize(bytes));
}
}
