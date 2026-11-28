// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QIcon>

class QAction;
class KActionCollection;
class QObject;
class QToolBar;
class QWidget;
class RibbonWindow;

namespace Ribbon
{
QIcon icon(const char *name);
void registerNavigation(KActionCollection &actions, RibbonWindow &ribbon);
void styleNavigation(QToolBar &toolbar);
void styleAddressFields(QWidget &window, QObject &paintFilter);
}
