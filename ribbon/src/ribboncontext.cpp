// SPDX-License-Identifier: GPL-2.0-or-later

#include "ribboncontext.h"

#include <KLocalizedString>

#include <algorithm>

namespace Ribbon
{
using namespace Qt::StringLiterals;

QList<ContextTab> allContextTabs()
{
    // Keep deferred tab names and context rules for 0.2.0; see TODO.
    return {
        {u"computer"_s, i18nc("ribbon context tab", "Computer")},
        {u"network"_s, i18nc("ribbon context tab", "Network"), false},
        {u"recycle-bin"_s, i18nc("ribbon context tab", "Recycle Bin Tools"), false},
        {u"search"_s, i18nc("ribbon context tab", "Search Tools")},
        {u"drive"_s, i18nc("ribbon context tab", "Drive Tools"), false},
        {u"picture"_s, i18nc("ribbon context tab", "Picture Tools"), false},
        {u"music"_s, i18nc("ribbon context tab", "Music Tools"), false},
        {u"video"_s, i18nc("ribbon context tab", "Video Tools"), false},
        {u"compressed"_s, i18nc("ribbon context tab", "Compressed Folder Tools"), false},
        {u"disc-image"_s, i18nc("ribbon context tab", "Disc Image Tools"), false},
        {u"shortcut"_s, i18nc("ribbon context tab", "Shortcut Tools"), false},
        {u"application"_s, i18nc("ribbon context tab", "Application Tools"), false},
        {u"library"_s, i18nc("ribbon context tab", "Library Tools"), false},
        {u"homegroup"_s, i18nc("ribbon context tab", "HomeGroup"), false},
    };
}

QString contextToolbarName(const QString &id)
{
    return id == u"computer" ? u"ribbonComputer"_s : u"ribbonContext_"_s + id;
}

QList<ContextTab> contextualTabs(const WinixExplorer::RibbonContext &state)
{
    QList<ContextTab> tabs;
    const auto definitions = allContextTabs();
    const auto add = [&tabs, &definitions](const char *id) {
        const auto name = QString::fromLatin1(id);
        const auto it = std::find_if(definitions.cbegin(), definitions.cend(), [&name](const auto &tab) { return tab.id == name; });
        if (it != definitions.cend() && it->enabled) {
            tabs.append(*it);
        }
    };
    const auto scheme = state.location.scheme();
    if (scheme == u"thispc") {
        add("computer");
    }
    if (scheme == u"remote" || scheme == u"network" || scheme == u"smb" || scheme == u"nfs" || scheme == u"sftp") {
        add("network");
    }
    if (scheme == u"trash") {
        add("recycle-bin");
    }
    if (state.searchTools) {
        add("search");
    }
    if (state.drive) {
        add("drive");
    }

    const auto hasMimePrefix = [&state](QStringView prefix) {
        return std::any_of(state.selectedMimeTypes.cbegin(), state.selectedMimeTypes.cend(), [prefix](const QString &mime) {
            return mime.startsWith(prefix) && mime != u"image/x-iso9660-image";
        });
    };
    if (hasMimePrefix(u"image/")) {
        add("picture");
    }
    if (hasMimePrefix(u"audio/")) {
        add("music");
    }
    if (hasMimePrefix(u"video/")) {
        add("video");
    }
    if (state.selectedMimeTypes.contains(u"application/zip"_s) || scheme == u"zip") {
        add("compressed");
    }
    if (state.selectedMimeTypes.contains(u"application/x-cd-image"_s) || state.selectedMimeTypes.contains(u"image/x-iso9660-image"_s)) {
        add("disc-image");
    }
    if (state.shortcutSelected) {
        add("shortcut");
    }
    if (state.applicationSelected) {
        add("application");
    }
    // These locations exist in the Windows Explorer namespace.
    if (scheme == u"library") {
        add("library");
    }
    if (scheme == u"homegroup") {
        add("homegroup");
    }
    return tabs;
}
}
