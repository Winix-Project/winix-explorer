// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef WINIXEXPLORER_DRIVELETTERDIALOG_H
#define WINIXEXPLORER_DRIVELETTERDIALOG_H

#include <functional>

class QAction;
class QMenu;
class QString;
class QWidget;

namespace DriveLetterDialog
{
QAction *addAction(QMenu &menu, QWidget &parent, const QString &id, std::function<void(const QString &)> reportError);
}

#endif
