// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QString>

class QColor;
class QFont;
class QPalette;

namespace Ribbon
{
QColor accentColor(const QPalette &palette);
QColor fieldBorderColor(const QPalette &palette);
QString styleSheet(const QPalette &palette, const QFont &font);
}
