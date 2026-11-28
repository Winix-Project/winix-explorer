// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QtPlugin>

class QWidget;
namespace KIO { class CopyJob; }

namespace WinixExplorer
{
// Optional extension: the host keeps its native paste behavior when absent.
class SameFolderPaste
{
public:
    virtual ~SameFolderPaste() = default;
    virtual void configurePasteCopyJob(KIO::CopyJob &job, QWidget *window) const = 0;
};
}

Q_DECLARE_INTERFACE(WinixExplorer::SameFolderPaste, "org.winix.SameFolderPaste/1.0")
