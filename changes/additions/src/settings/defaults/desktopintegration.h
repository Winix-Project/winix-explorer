// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QString>

namespace WinixExplorer::DesktopIntegration
{
QString configPath();
bool enabled(const char *key);
// Runs before QApplication/desktop-service initialization, in the desktop XDG environment.
int configure(int argc, char **argv);
}
