// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QByteArray>
#include <QImage>
#include <QSize>

namespace WinixPreview {
constexpr qsizetype MaxPowerPointSvgBytes = 16 * 1024 * 1024;
QByteArray powerPointImageUri(QByteArrayView data, const QByteArray &mime);
QImage renderPowerPointSvg(QByteArrayView svg, QSize target);
}
