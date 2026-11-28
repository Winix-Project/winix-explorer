// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

class QWidget;
namespace KIO { class CopyJob; }

namespace ExplorerExperience
{
void configureSameFolderPaste(KIO::CopyJob &job, QWidget *window);
}
