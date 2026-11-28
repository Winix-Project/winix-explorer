// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QString>
#include <functional>

class QMenu;
class QWidget;

namespace ThisPc
{
void addUnknownPartitionActions(QMenu &menu, QWidget &parent, const QString &source, const QString &letterId,
                                const std::function<void(const QString &)> &reportError);
}
