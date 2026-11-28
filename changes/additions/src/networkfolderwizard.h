// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef NETWORKFOLDERWIZARD_H
#define NETWORKFOLDERWIZARD_H

#include "winixexplorer_export.h"

#include <KService>

class QObject;

namespace NetworkFolderWizard
{
WINIXEXPLORER_EXPORT KService::Ptr service();
WINIXEXPLORER_EXPORT void launch(const KService::Ptr &service, QObject &parent);
}

#endif
