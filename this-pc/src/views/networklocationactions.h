// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef NETWORKLOCATIONACTIONS_H
#define NETWORKLOCATIONACTIONS_H

#include <QIcon>

class KFilePlacesModel;
class QAction;
class QMenu;
class QString;
class QWidget;

namespace ThisPc
{
QAction *addNetworkShortcutActions(QMenu &menu, QWidget &parent, KFilePlacesModel &places, const QString &id, const QIcon &icon = {});
QAction *addNetworkDriveActions(QMenu &menu, QWidget &parent, KFilePlacesModel &places, const QString &id, const QIcon &icon = {});
}

#endif
