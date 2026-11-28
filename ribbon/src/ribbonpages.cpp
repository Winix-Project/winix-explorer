// SPDX-License-Identifier: GPL-2.0-or-later

#include "ribbonpages.h"
#include "ribbonnavigation.h"
#include "plugins/sortdirectionpolicy.h"

#include <KActionCollection>
#include <KActionMenu>
#include <KLocalizedString>

#include <QHash>
#include <QMenu>

#include <algorithm>
#include <initializer_list>

namespace Ribbon
{
namespace
{
using enum Presentation;

void arrangeSortMenu(QMenu &menu)
{
    QList<QAction *> remaining;
    for (auto *action : menu.actions()) {
        menu.removeAction(action);
        if (!action->isSeparator()) {
            remaining.append(action);
        } else if (action->parent() == &menu) {
            delete action;
        }
    }
    const auto take = [&](std::initializer_list<const char *> names) {
        QList<QAction *> group;
        for (const auto *name : names) {
            const auto found = std::find_if(remaining.cbegin(), remaining.cend(), [name](const QAction *action) {
                return action->objectName() == QLatin1String(name);
            });
            if (found != remaining.cend()) {
                auto *action = *found;
                group.append(action);
                remaining.removeOne(action);
            }
        }
        return group;
    };
    const auto append = [&](const QList<QAction *> &group) {
        if (group.isEmpty()) {
            return;
        }
        if (!menu.actions().isEmpty()) {
            menu.addSeparator();
        }
        menu.addActions(group);
    };
    const bool descendingFirst = std::any_of(remaining.cbegin(), remaining.cend(), [](const QAction *action) {
        return action->objectName() == QLatin1String("descending")
            && action->property(WinixExplorer::SortDirection::descendingFirstProperty).toBool();
    });
    const auto direction = descendingFirst ? take({"descending", "ascending"}) : take({"ascending", "descending"});
    const auto folders = take({"folders_first", "hidden_last"});
    append(take({"sort_by_text", "sort_by_type", "sort_by_size"}));
    append(take({"sort_by_deletiontime", "sort_by_modificationtime", "sort_by_creationtime", "sort_by_accesstime"}));
    append(take({"sort_by_tags", "sort_by_rating", "sort_by_comment"}));
    append(remaining); // Native metadata submenus and any future criteria keep their source order.
    append(direction);
    append(folders);
}

QList<Command> view()
{
    const auto panes = i18nc("ribbon group", "Panes");
    const auto layout = i18nc("ribbon group", "Layout");
    const auto current = i18nc("ribbon group", "Current view");
    const auto show = i18nc("ribbon group", "Show/hide");

    return {
        {"ribbon_panes", panes, i18nc("ribbon command", "Navigation\npane"), "navigation-pane", Large},
        {"show_winixpreview_panel", panes, i18nc("ribbon command", "Preview pane"), "preview-pane", Gallery},
        {"show_information_panel", panes, i18nc("ribbon command", "Details pane"), "details-pane", Gallery},
        {"ribbon_icon_size_256", layout, i18nc("ribbon command", "Extra large icons"), "icons-extra", LayoutGallery},
        {"ribbon_icon_size_16", layout, i18nc("ribbon command", "Small icons"), "icons-small", LayoutGallery},
        {"ribbon_tiles", layout, i18nc("ribbon command", "Tiles"), "tiles", LayoutGallery},
        {"ribbon_icon_size_96", layout, i18nc("ribbon command", "Large icons"), "icons-large", LayoutGallery},
        {"compact", layout, i18nc("ribbon command", "List"), "list", LayoutGallery},
        {"ribbon_content", layout, i18nc("ribbon command", "Content"), "content", LayoutGallery},
        {"ribbon_icon_size_48", layout, i18nc("ribbon command", "Medium icons"), "icons-medium", LayoutGallery},
        {"explorer_details", layout, i18nc("ribbon command", "Details"), "details", LayoutGallery},
        {"details", layout, i18nc("ribbon command", "Details Tree"), "details", LayoutGallery},
        {"sort", current, i18nc("ribbon command", "Sort\nby"), "sort", Large},
        {"ribbon_group_by", current, i18nc("ribbon command", "Group\nby"), "group", Large},
        {"additional_info", current, i18nc("ribbon command", "Add columns"), "columns", Small},
        {"ribbon_fit_columns", current, i18nc("ribbon command", "Size all columns to fit"), "fit-columns", Small},
        {"ribbon_selection_markers", show, i18nc("ribbon command", "Item check boxes"), "", Check},
        {"ribbon_extensions", show, i18nc("ribbon command", "File name extensions"), "", Check},
        {"show_hidden_files", show, i18nc("ribbon command", "Hidden items"), "", Check},
        {"ribbon_compact_density", show, i18nc("ribbon command", "Compact\nview"), "density", Large},
        {"options_configure", {}, i18nc("ribbon command", "Options"), "options", Large},
    };
}

QList<Command> home()
{
    const auto clipboard = i18nc("ribbon group", "Clipboard");
    const auto organise = i18nc("ribbon group", "Organise");
    const auto create = i18nc("ribbon group", "New");
    const auto open = i18nc("ribbon group", "Open");
    const auto select = i18nc("ribbon group", "Select");
    const auto filter = i18nc("ribbon group", "Filter");
    return {
        {"add_to_places", clipboard, i18nc("ribbon command", "Pin to\nPlaces"), "pin", Large},
        {"edit_copy", clipboard, i18nc("ribbon command", "Copy"), "copy", Large},
        {"edit_paste", clipboard, i18nc("ribbon command", "Paste"), "paste", Large},
        {"edit_cut", clipboard, i18nc("ribbon command", "Cut"), "cut", Large},
        {"copy_location", clipboard, i18nc("ribbon command", "Copy path"), "copy-path", Small},
        {"ribbon_paste_shortcut", clipboard, i18nc("ribbon command", "Paste shortcut"), "shortcut", Small},
        {"ribbon_move_to", organise, i18nc("ribbon command", "Move\nto"), "move-to", Large},
        {"ribbon_copy_to", organise, i18nc("ribbon command", "Copy\nto"), "copy-to", Large},
        {"movetotrash", organise, i18nc("ribbon command", "Delete"), "trash", Large},
        {"renamefile", organise, i18nc("ribbon command", "Rename"), "rename", Large},
        {"create_dir", create, i18nc("ribbon command", "New\nfolder"), "new-folder", Large},
        {"new_menu", create, i18nc("ribbon command", "New"), "new", Large},
        {"properties", open, i18nc("ribbon command", "Properties"), "properties", Large},
        {"ribbon_open_selection", open, i18nc("ribbon command", "Open"), "open", Small},
        {"ribbon_open_with", open, i18nc("ribbon command", "Open with"), "open-with", Small},
        {"edit_select_all", select, i18nc("ribbon command", "Select all"), "select-all", Small},
        {"ribbon_select_none", select, i18nc("ribbon command", "Select none"), "select-none", Small},
        {"invert_selection", select, i18nc("ribbon command", "Invert selection"), "invert", Small},
        {"toggle_filter", filter, i18nc("ribbon command", "Filters"), "filter", Large},
    };
}

QList<Command> share()
{
    const auto send = i18nc("ribbon group", "Send");
    const auto sharing = i18nc("ribbon group", "Access");
    return {
        {"ribbon_share", send, i18nc("ribbon command", "Share"), "share", Large},
        {"ribbon_email", send, i18nc("ribbon command", "Email"), "email", Large},
        {"ribbon_compress", send, i18nc("ribbon command", "Compress"), "zip", Large},
        {"ribbon_specific_people", sharing, i18nc("ribbon command", "Share\nfolder"), "share-folder", Large},
        {"ribbon_advanced_security", sharing, i18nc("ribbon command", "Permissions"), "security", Large},
    };
}

QList<Command> computer()
{
    const auto add = i18nc("ribbon group", "Add");
    const auto encrypted = i18nc("ribbon group", "Encrypted Storage");
    const auto system = i18nc("ribbon group", "System");
    return {
        {"thispc_add_folder", add, i18nc("ribbon command", "Add\nFolder"), "new-folder", Large},
        {"thispc_add_network_location", add, i18nc("ribbon command", "Add Network\nLocation"), "network-location", Large},
        {"thispc_add_encrypted_container", encrypted, i18nc("ribbon command", "Add Encrypted\nContainer"), "encrypted-container", Large},
        {"thispc_add_encrypted_drive", encrypted, i18nc("ribbon command", "Add Encrypted\nDrive"), "encrypted-drive", Large},
        {"thispc_properties", system, i18nc("ribbon command", "Properties"), "properties", Large},
        {"thispc_manage_disks", system, i18nc("ribbon command", "Manage Disks"), "manage-disks", Large},
        {"thispc_refresh", system, i18nc("ribbon command", "Refresh"), "refresh", Large},
    };
}

QList<Command> file()
{
    const auto window = i18nc("ribbon group", "Window");
    const auto options = i18nc("ribbon group", "Options");
    return {
        {"file_new", window, i18nc("ribbon command", "Open new\nwindow"), "window", Large},
        {"new_tab", window, i18nc("ribbon command", "New\ntab"), "new", Large},
        {"open_terminal_here", window, i18nc("ribbon command", "Open\nterminal"), "terminal", Large},
        {"options_configure", options, i18nc("ribbon command", "Folder and\nsearch options"), "options", Large},
        {"options_configure_toolbars", options, i18nc("ribbon command", "Configure\ntoolbars"), "properties", Large},
        {"options_show_menubar", options, i18nc("ribbon command", "Show\nmenubar"), "list", Large},
        {"file_quit", {}, i18nc("ribbon command", "Close"), "close", Large},
    };
}

QList<Command> search()
{
    const auto location = i18nc("ribbon group", "Location");
    const auto refine = i18nc("ribbon group", "Refine");
    const auto options = i18nc("ribbon group", "Options");
    const auto close = i18nc("ribbon group", "Close");
    // Deliberately presentation-only. Native KDE controls remain beside these.
    return {
        {"ribbon_search_current_folder", location, i18nc("ribbon command", "Current folder"), "new-folder", Small, true},
        {"ribbon_search_all_subfolders", location, i18nc("ribbon command", "All subfolders"), "search-subfolders", Small, true},
        {"ribbon_search_again_in", location, i18nc("ribbon command", "Search again in"), "search", Small, true},
        {"ribbon_search_date_modified", refine, i18nc("ribbon command", "Date\nmodified"), "search-date", Large, true},
        {"ribbon_search_kind", refine, i18nc("ribbon command", "Kind"), "search-kind", Small, true},
        {"ribbon_search_size", refine, i18nc("ribbon command", "Size"), "search-size", Small, true},
        {"ribbon_search_other_properties", refine, i18nc("ribbon command", "Other properties"), "properties", Small, true},
        {"ribbon_search_recent", options, i18nc("ribbon command", "Recent searches"), "history", Small, true},
        {"ribbon_search_advanced", options, i18nc("ribbon command", "Advanced options"), "options", Small, true},
        {"ribbon_search_save", options, i18nc("ribbon command", "Save search"), "search-save", Small, true},
        {"ribbon_search_open_location", options, i18nc("ribbon command", "Open file\nlocation"), "open", Large, true},
        {"ribbon_search_close", close, i18nc("ribbon command", "Close\nsearch"), "close", Large, true},
    };
}

void addNavigationPaneActions(QMenu &menu, KActionCollection &actions)
{
    auto *places = actions.action(QStringLiteral("show_places_panel"));
    auto *pane = menu.addAction(i18nc("@action:inmenu", "Navigation pane"));
    pane->setCheckable(true);
    pane->setChecked(places->isChecked());
    QObject::connect(places, &QAction::toggled, pane, &QAction::setChecked);
    QObject::connect(pane, &QAction::triggered, places, &QAction::trigger);

    menu.addSeparator();
    for (const auto *id : {"ribbon_show_places", "ribbon_show_remote", "ribbon_show_recent", "ribbon_show_search_for",
                           "ribbon_show_devices", "ribbon_show_removable_devices", "ribbon_show_tags"}) {
        if (auto *action = actions.action(QString::fromLatin1(id))) {
            menu.addAction(action);
        }
    }


}
}

QString toolbarName(Page page)
{
    switch (page) {
    case Page::File:
        return QStringLiteral("ribbonFile");
    case Page::Home:
        return QStringLiteral("ribbonHome");
    case Page::Share:
        return QStringLiteral("ribbonShare");
    case Page::View:
        return QStringLiteral("ribbonView");
    case Page::Computer:
        return QStringLiteral("ribbonComputer");
    case Page::Search:
        return QStringLiteral("ribbonContext_search");
    case Page::Custom:
        return {};
    }
    Q_UNREACHABLE();
}

QList<Command> commands(Page page)
{
    switch (page) {
    case Page::File:
        return file();
    case Page::Home:
        return home();
    case Page::Share:
        return share();
    case Page::View:
        return view();
    case Page::Computer:
        return computer();
    case Page::Search:
        return search();
    case Page::Custom:
        return {};
    }
    Q_UNREACHABLE();
}

void registerCommands(KActionCollection &actions)
{
    for (const auto page : {Page::File, Page::Home, Page::Share, Page::View, Page::Computer, Page::Search}) {
        for (const auto &command : commands(page)) {
            const auto id = QString::fromLatin1(command.id);
            if (!actions.action(id)) {
                auto *placeholder = actions.addAction(id);
                placeholder->setText(QString(command.text).replace(QLatin1Char('\n'), QLatin1Char(' ')));
                placeholder->setIcon(icon(command.icon));
                placeholder->setEnabled(false);
                placeholder->setToolTip(command.placeholder ? i18nc("ribbon unavailable command", "Visual layout only; this command has no function yet")
                                                            : i18nc("ribbon unavailable command", "Unavailable in this installation"));
                if (command.placeholder) {
                    // Deferred Windows search commands stay hidden in saved layouts too.
                    placeholder->setVisible(false);
                    placeholder->setProperty("ribbonVisualOnly", true);
                    if (id == QLatin1String("ribbon_search_again_in") || id == QLatin1String("ribbon_search_date_modified")
                        || id == QLatin1String("ribbon_search_kind") || id == QLatin1String("ribbon_search_size")
                        || id == QLatin1String("ribbon_search_other_properties") || id == QLatin1String("ribbon_search_recent")
                        || id == QLatin1String("ribbon_search_advanced")) {
                        auto *menu = new QMenu(qobject_cast<QWidget *>(actions.parent()));
                        placeholder->setMenu(menu);
                        QObject::connect(placeholder, &QObject::destroyed, menu, &QObject::deleteLater);
                    }
                }
            }
        }
    }
}

void registerViewMenus(KActionCollection &actions)
{
    const QHash<QByteArray, QString> dateLabels{
        {"modificationtime", i18nc("@action:inmenu", "Date modified")},
        {"creationtime", i18nc("@action:inmenu", "Date created")},
        {"accesstime", i18nc("@action:inmenu", "Date accessed")},
        {"deletiontime", i18nc("@action:inmenu", "Date deleted")},
    };
    for (auto it = dateLabels.cbegin(); it != dateLabels.cend(); ++it) {
        if (auto *action = actions.action(QStringLiteral("sort_by_") + QString::fromLatin1(it.key()))) {
            action->setText(it.value());
        }
    }
    if (auto *sort = actions.action(QStringLiteral("sort")); sort && sort->menu()) {
        arrangeSortMenu(*sort->menu());
    }

    auto *panes = actions.add<KActionMenu>(QStringLiteral("ribbon_panes"));
    panes->setText(i18nc("ribbon command", "Navigation Pane"));
    panes->setIcon(Ribbon::icon("navigation-pane"));
    panes->setPopupMode(QToolButton::InstantPopup);
    addNavigationPaneActions(*panes->menu(), actions);

    auto *groupBy = actions.add<KActionMenu>(QStringLiteral("ribbon_group_by"));
    groupBy->setText(i18nc("ribbon command", "Group By"));
    groupBy->setIcon(Ribbon::icon("group"));
    groupBy->setPopupMode(QToolButton::InstantPopup);
    auto *hostGrouping = qobject_cast<KActionMenu *>(actions.action(QStringLiteral("group_by")));
    groupBy->setEnabled(hostGrouping && hostGrouping->isEnabled());
    if (hostGrouping) {
        QList<QAction *> criteria;
        for (QAction *criterion : hostGrouping->menu()->actions()) {
            if (criterion->isSeparator()) {
                continue;
            }
            const auto label = dateLabels.constFind(criterion->data().toByteArray());
            if (label != dateLabels.cend()) {
                criterion->setText(label.value());
            }
            criteria.append(criterion);
        }
        // Keep the same role order and sections as Context Menu's group-options profile.
        const char *const roles[]{"", nullptr, "text", "type", "extension", "size", nullptr,
                                  "deletiontime", "modificationtime", "creationtime", "accesstime", nullptr, "tags", "rating"};
        for (const auto *role : roles) {
            if (!role) {
                groupBy->addSeparator();
                continue;
            }
            const auto criterion = std::find_if(criteria.cbegin(), criteria.cend(), [role](const QAction *action) {
                return action->data().toByteArray() == role;
            });
            if (criterion != criteria.cend()) {
                groupBy->addAction(*criterion);
                criteria.removeOne(*criterion);
            }
        }
        if (!criteria.isEmpty()) {
            groupBy->addSeparator();
        }
        for (auto *criterion : criteria) {
            groupBy->addAction(criterion);
        }
        QObject::connect(hostGrouping, &QAction::changed, groupBy, [groupBy, hostGrouping] {
            groupBy->setEnabled(hostGrouping->isEnabled());
        });
    }
}
}
