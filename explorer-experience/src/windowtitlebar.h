// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

class QMainWindow;

namespace ExplorerExperience
{
// Owned by the window. An absent/older Experience module leaves native decoration intact.
void installWindowTitleBar(QMainWindow *window);
}
