// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "winixexplorer_export.h"

class QWidget;
namespace KIO { class CopyJob; }

namespace WinixExplorer::ExplorerExperience
{
WINIXEXPLORER_EXPORT void configurePasteCopyJob(KIO::CopyJob &job, QWidget *window);
}
