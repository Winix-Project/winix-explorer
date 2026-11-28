// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QByteArray>

namespace WinixExplorer::RecycleBin
{
// Keep message IDs, contexts, plurals and all unrelated translations intact.
QByteArray rewriteCatalog(const QByteArray &catalog);

// Call before the first KIO/KConfigWidgets translation lookup, in Explorer only.
// The private temporary catalogs never enter XDG_DATA_DIRS or child processes.
// An explicit LANGUAGE under C/POSIX activates an available message locale
// after Qt startup; numeric/date locales and environment variables stay intact.
void initializeTranslations();
}
