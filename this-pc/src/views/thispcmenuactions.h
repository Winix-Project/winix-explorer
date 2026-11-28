// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef THISPCMENUACTIONS_H
#define THISPCMENUACTIONS_H

#include <functional>
#include <QIcon>

class QAction;
class KFilePlacesModel;
class QIcon;
class QMenu;
class QString;
class QUrl;
class QWidget;

namespace ThisPc
{
QAction *createPartitionManagerAction(QWidget &parent);
QAction *createPropertiesAction(QWidget &parent);
QAction *addPartitionManagerAction(QMenu &menu, QWidget &parent);
QAction *addThisPcStartAction(QMenu &menu, QWidget &parent, const QString &label, const QIcon &icon);
QAction *addPropertiesAction(QMenu &menu, QWidget &parent);
QAction *addOpenTerminalAction(QMenu &menu, QWidget &parent, const QUrl &url, std::function<QUrl()> currentUrl = {});
QAction *addPinToPlacesAction(QMenu &menu, QWidget &parent, KFilePlacesModel &places, const QUrl &url, const QString &label, const QIcon &icon = {});
QAction *addPinToStartAction(QMenu &menu, QWidget &parent, const QUrl &url, const QString &label, const QIcon &icon = {});
void resolveNetworkLocalPath(QWidget &parent, const QUrl &url, std::function<void(const QString &, const QString &)> done);
void addFolderMenuActions(QMenu &menu, QWidget &parent, KFilePlacesModel &places, const QUrl &url, const QString &label);
void addDriveMenuActions(QMenu &menu, QWidget &parent, KFilePlacesModel &places, const QUrl &url, const QString &label, const QIcon &icon);
void addRegisteredVolumePins(QMenu &menu, QWidget &parent, KFilePlacesModel &places, const QUrl &url, const QString &label, const QIcon &icon);
}

#endif
