// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QList>
#include <QString>

class KActionCollection;

namespace Ribbon
{
enum class Page { File, Home, Share, View, Computer, Search, Custom };

enum class Presentation { Large, Small, Gallery, LayoutGallery, Check };

struct Command {
    const char *id;
    QString group;
    QString text;
    const char *icon;
    Presentation presentation;
    bool placeholder = false;
};

QString toolbarName(Page page);
QList<Command> commands(Page page);
void registerCommands(KActionCollection &actions);
void registerViewMenus(KActionCollection &actions);
}
