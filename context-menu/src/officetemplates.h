// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QList>

class QAction;
class QMenu;

namespace ContextMenu
{
QList<QAction *> officeTemplateActions(QMenu &menu);
}
