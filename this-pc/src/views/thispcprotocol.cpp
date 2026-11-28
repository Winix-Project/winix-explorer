/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include <KPluginFactory>

// Places uses KIO protocol metadata to distinguish local and remote entries.
// WinixExplorer handles this location itself, so the factory provides no worker.
K_PLUGIN_FACTORY_WITH_JSON(KPLUGINFACTORY_PLUGIN_CLASS_INTERNAL_NAME, "thispcprotocol.json", )

#include "thispcprotocol.moc"
