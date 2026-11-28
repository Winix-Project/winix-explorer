// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "winixexplorer_export.h"

#include <QDir>
#include <QUrl>

namespace WinixExplorer::FileShortcut
{
WINIXEXPLORER_EXPORT QString writableLocalDirectory(const QUrl &url);
WINIXEXPLORER_EXPORT bool create(const QDir &destination, const QUrl &source, QUrl *createdUrl = nullptr);
}
