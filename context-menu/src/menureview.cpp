// SPDX-License-Identifier: GPL-2.0-or-later

#include "menureview.h"
#include "contextmenuplugin.h"
#include "sortdirectionpolicy.h"
#include "officetemplates.h"

#include <KDesktopFile>
#include <KIO/FileUndoManager>
#include <KLocalizedString>

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QSet>

#include <algorithm>

namespace ContextMenu
{
namespace
{
using WinixExplorer::ContextMenu::commandProperty;

const QJsonObject &rules()
{
    static const auto result = [] {
        QFile file(QStringLiteral(":/winixexplorer/context-menu/windows-commands.json"));
        if (!file.open(QIODevice::ReadOnly)) {
            return QJsonObject{};
        }
        return QJsonDocument::fromJson(file.readAll()).object();
    }();
    return result;
}

QString findCommandKey(const QAction &action)
{
    const auto tag = action.property(commandProperty).toString();
    if (!tag.isEmpty()) {
        return tag;
    }
    const auto name = action.objectName();
    const auto aliases = rules().value(QLatin1String("aliases")).toObject();
    if (const auto alias = aliases.value(name).toString(); !alias.isEmpty()) {
        return alias;
    }
    auto label = action.text().section(u'\t', 0, 0);
    label = label.remove(u'&').replace(QStringLiteral("..."), QStringLiteral("…")).trimmed().toCaseFolded();
    if (const auto alias = aliases.value(label).toString(); !alias.isEmpty()) {
        return alias;
    }
    if (rules().value(QLatin1String("commands")).toObject().contains(label)) {
        return label;
    }
    const auto icon = action.icon().name();
    return aliases.value(icon).toString(label);
}

QString comparableLabel(QString text)
{
    return text.section(u'\t', 0, 0).remove(u'&').replace(QStringLiteral("..."), QStringLiteral("…")).trimmed().toCaseFolded();
}

bool excludedRenameAction(const QAction &action)
{
    // KTextEdit creates these actions without stable object names or icons.
    // Match both their source labels and their own translation domain.
    const QSet<QString> labels{
        comparableLabel(QStringLiteral("Check Spelling…")),
        comparableLabel(i18ndc("ktextwidgets6", "@action:inmenu", "Check Spelling…")),
        comparableLabel(QStringLiteral("Auto Spell Check")),
        comparableLabel(i18nd("ktextwidgets6", "Auto Spell Check")),
        comparableLabel(QStringLiteral("Speak Text")),
        comparableLabel(i18nd("ktextwidgets6", "Speak Text")),
        comparableLabel(QStringLiteral("Allow Tabulations")),
        comparableLabel(i18nd("ktextwidgets6", "Allow Tabulations")),
    };
    return labels.contains(comparableLabel(action.text()));
}

QString localizedCommandKey(const QAction &action, const QString &key)
{
    // These KDE actions have no stable object name. Match the labels from their own translation domains.
    static const QHash<QString, QString> labels{
        {comparableLabel(i18ndc("ark", "@action:inmenu Compress submenu in Winix Explorer context menu", "Compress")), QStringLiteral("compress")},
        {comparableLabel(i18ndc("kio5_admin", "@action", "Open as Administrator")), QStringLiteral("open as administrator")},
        {comparableLabel(i18nd("baloowidgets5", "Assign Tags")), QStringLiteral("assign tags")},
        {comparableLabel(i18nd("purpose6_fileitemaction", "Share")), QStringLiteral("share")},
    };
    return labels.value(comparableLabel(action.text()), key);
}

QString localizedLabel(const QString &text)
{
    return i18ndc("winixexplorer-context-menu", "Menu command", text.toUtf8().constData());
}

QString thisPcCommandKey(const QAction &action, const QString &key)
{
    // The This PC plugin creates these native actions in WinixExplorer's translation domain.
    static const QHash<QString, QString> labels{
        {comparableLabel(i18ndc("winixexplorer", "@action:inmenu", "Open in Split View")), QStringLiteral("open split view")},
        {comparableLabel(i18ndc("winixexplorer", "@action:inmenu", "Refresh")), QStringLiteral("refresh")},
        {comparableLabel(i18ndc("winixexplorer", "@action:inmenu", "Add Folder")), QStringLiteral("add folder")},
        {comparableLabel(i18ndc("winixexplorer", "@action:inmenu", "Add Network Location")), QStringLiteral("add network location")},
        {comparableLabel(i18ndc("winixexplorer", "@action:inmenu", "Add Encrypted Container File")), QStringLiteral("add encrypted container file")},
        {comparableLabel(i18ndc("winixexplorer", "@action:inmenu", "Add Encrypted Drive or Partition")), QStringLiteral("add encrypted drive or partition")},
        {comparableLabel(i18ndc("winixexplorer", "@action:inmenu", "Open KDE Partition Manager")), QStringLiteral("open kde partition manager")},
        {comparableLabel(i18ndc("winixexplorer", "@action:inmenu", "Properties")), QStringLiteral("properties")},
        {comparableLabel(i18ndc("winixexplorer", "@action:inmenu File", "Properties")), QStringLiteral("properties")},
        {comparableLabel(i18ndc("winixexplorer", "@action:inmenu Edit a folder in This PC", "Edit folder")), QStringLiteral("edit folder")},
        {comparableLabel(i18ndc("winixexplorer", "@action:inmenu Hide a folder from This PC", "Hide")), QStringLiteral("hide")},
    };
    return labels.value(comparableLabel(action.text()), key);
}

void attach(QMenu &menu, const QList<QAction *> &actions)
{
    auto *defaultAction = menu.defaultAction();
    for (auto *action : menu.actions()) {
        menu.removeAction(action);
    }
    menu.addActions(actions);
    if (defaultAction && actions.contains(defaultAction)) {
        menu.setDefaultAction(defaultAction);
    }
}
}

QString commandKey(const QAction &action)
{
    return findCommandKey(action);
}

void Layout::saveText(QAction &action)
{
    if (std::none_of(actionTexts.cbegin(), actionTexts.cend(), [&action](const auto &state) { return state.action == &action; })) {
        actionTexts.append({&action, action.text(), action.toolTip()});
    }
}

void Layout::setLabel(QAction &action, const QString &label, bool fixed)
{
    if (label.isEmpty() || (!fixed && action.text().section(u'\t', 0, 0).remove(u'&') == label)) {
        return;
    }
    saveText(action);
    auto text = label;
    // Retain an existing mnemonic when the corresponding letter is still present.
    const auto source = action.text().section(u'\t', 0, 0);
    for (int i = 0; i + 1 < source.size(); ++i) {
        if (source.at(i) != u'&') {
            continue;
        }
        if (source.at(i + 1) == u'&') {
            ++i;
            continue;
        }
        const auto at = text.indexOf(source.at(i + 1), 0, Qt::CaseInsensitive);
        if (at >= 0) {
            text.insert(at, u'&');
        }
        break;
    }
    const auto hint = action.text().indexOf(u'\t');
    if (hint >= 0) {
        text += action.text().mid(hint);
    }
    // Native owners can update labels while a popup is open (for example Undo: Rename).
    // Retain their latest text for restoration while keeping the visible/accessibility label stable.
    auto state = std::find_if(actionTexts.begin(), actionTexts.end(), [&action](const auto &entry) { return entry.action == &action; });
    state->label = text;
    if (!state->changed) {
        state->changed = QObject::connect(&action, &QAction::changed, &action, [this, pointer = QPointer(&action)] {
            const auto current = std::find_if(actionTexts.begin(), actionTexts.end(), [pointer](const auto &entry) { return entry.action == pointer; });
            if (!pointer || current == actionTexts.end() || current->updating || pointer->text() == current->label) {
                return;
            }
            current->text = pointer->text();
            current->updating = true;
            pointer->setText(current->label);
            current->updating = false;
        });
    }
    state->updating = true;
    // Qt's accessibility and mnemonic handling see the same label as the renderer.
    action.setText(text);
    state->updating = false;
}

void Layout::setToolTip(QAction &action, const QString &text)
{
    saveText(action);
    for (auto &state : actionTexts) {
        if (state.action == &action) {
            state.toolTipChanged = true;
            break;
        }
    }
    action.setToolTip(text);
}

Layout::~Layout()
{
    restoreTexts();
}

void Layout::restoreTexts()
{
    for (const auto &state : std::as_const(actionTexts)) {
        QObject::disconnect(state.changed);
    }
    for (const auto &state : std::as_const(actionTexts)) {
        if (state.action) {
            state.action->setText(state.fileUndo ? KIO::FileUndoManager::self()->undoText() : state.text);
            if (state.toolTipChanged) {
                state.action->setToolTip(state.toolTip);
            }
        }
    }
    actionTexts.clear();
}

void Layout::arrange(QMenu &menu, const QString &surface)
{
    const auto panelRoot = surface.section(QLatin1Char('.'), 0, 0);
    const int panelNumber = panelRoot.startsWith(QLatin1Char('C')) ? panelRoot.mid(1).toInt() : 0;
    const bool panelMenu = panelNumber >= 1 && panelNumber <= 10;
    // Native surfaces and hosted menus keep their labels and layout throughout their submenus.
    const bool hostedMenu = panelRoot == QLatin1String("F2");
    const bool nativeSurface = panelRoot.startsWith(QLatin1Char('D')) || panelRoot.startsWith(QLatin1Char('E')) || hostedMenu;
    const auto profileSurface = nativeSurface ? panelRoot : surface;
    const auto profileName = rules().value(QLatin1String("surfaces")).toObject().value(profileSurface).toString();
    const auto profile = rules().value(QLatin1String("profiles")).toObject().value(profileName).toArray();
    if (profileName == QLatin1String("normal only")) {
        for (auto *action : menu.actions()) {
            if (!action->isSeparator()) {
                rows.insert(action, {false, false, hostedMenu});
            }
        }
        return;
    }
    if (profile.isEmpty()) {
        for (auto *action : menu.actions()) {
            if (!action->isSeparator() && !WinixExplorer::ContextMenu::isOpenWithApplication(*action)) {
                setLabel(*action, localizedLabel(action->text().section(u'\t', 0, 0).remove(u'&')));
            }
        }
        return;
    }

    const auto initial = menu.actions();
    const bool symbolicLink = surface == QLatin1String("A4");
    const bool searchResult = surface == QLatin1String("A8");
    const bool recentFile = surface == QLatin1String("A9.file") || surface == QLatin1String("A10");
    const bool timelineFolder = surface == QLatin1String("A10.folder");
    const bool recentLocation = surface == QLatin1String("A9");
    const bool multipleFiles = surface == QLatin1String("A5");
    const bool multiSelectionWithFiles = multipleFiles || surface == QLatin1String("A7");
    const auto labelSurface = surface.startsWith(QLatin1String("A11.")) ? QStringLiteral("A1.") + surface.mid(4)
        : (timelineFolder || recentLocation) ? QStringLiteral("A3") : (multiSelectionWithFiles || recentFile) ? QStringLiteral("A2") : surface;
    const auto labels = rules().value(QLatin1String("labels")).toObject().value(labelSurface).toObject();
    const bool sorting = profileName == QLatin1String("sort options");

    const bool singleFile = surface == QLatin1String("A2");
    const bool inlineRename = surface == QLatin1String("A14");
    const bool columnHeader = surface == QLatin1String("A13");
    const bool thisPcBackground = profileName == QLatin1String("this pc");
    const bool thisPcFolder = profileName == QLatin1String("this pc folder");
    const bool thisPcSidebar = surface == QLatin1String("B12");
    const bool thisPcSystem = surface == QLatin1String("B5");
    const bool thisPcLocalDrive = surface == QLatin1String("B6") || surface == QLatin1String("B7");
    const bool thisPcUnknownPartition = surface == QLatin1String("B8");
    const bool thisPcEncrypted = surface == QLatin1String("B9");
    const bool integrateActions = sorting || surface == QLatin1String("A1") || surface == QLatin1String("A11") || surface == QLatin1String("A12")
        || singleFile || inlineRename || columnHeader || thisPcBackground || thisPcFolder || thisPcSystem || thisPcLocalDrive || thisPcUnknownPartition || thisPcEncrypted || thisPcSidebar
        || surface == QLatin1String("B10") || surface == QLatin1String("B11") || surface == QLatin1String("F1") || panelMenu;
    const bool reviewMultipleSelection = multiSelectionWithFiles || surface == QLatin1String("A6");
    const bool reviewedItem = singleFile || symbolicLink || surface == QLatin1String("A3") || reviewMultipleSelection || searchResult || recentFile || timelineFolder || recentLocation;
    const bool reviewedRoot = integrateActions || reviewedItem;
    const bool newMenu = surface == QLatin1String("A1.new");
    const auto htmlLabel = newMenu ? comparableLabel(KDesktopFile(QStringLiteral(":/kio5/newfile-templates/HTMLFile.desktop")).readName()) : QString{};
    const auto officeActions = newMenu ? officeTemplateActions(menu) : QList<QAction *>{};
    for (auto *action : officeActions) {
        inserted.append(action);
    }
    const bool grouping = profileName == QLatin1String("group options");
    // Sort direction labels come from the active native role (A-Z, Oldest First, etc.).
    const auto definitions = (grouping || sorting) ? QJsonObject{} : rules().value(QLatin1String("commands")).toObject();
    QHash<QString, QAction *> lookup;
    for (auto *action : initial + officeActions) {
        if (action->isVisible() && !action->isSeparator()) {
            auto canonical = commandKey(*action);
            const auto name = action->objectName();
            if (surface == QLatin1String("F1") && action->data().metaType() == QMetaType::fromType<Qt::DropAction>()) {
                switch (action->data().value<Qt::DropAction>()) {
                case Qt::CopyAction: canonical = QStringLiteral("copy here"); break;
                case Qt::MoveAction: canonical = QStringLiteral("move here"); break;
                case Qt::LinkAction: canonical = QStringLiteral("link here"); break;
                default: break;
                }
            } else if (surface == QLatin1String("F1") && action->icon().name() == QLatin1String("process-stop")) {
                canonical = QStringLiteral("cancel");
            } else if (panelMenu && name == QLatin1String("lock_panels")) {
                canonical = QStringLiteral("lock panels");
            } else if (panelMenu && comparableLabel(action->text()) == comparableLabel(i18ndc("winixexplorer", "@action:inmenu", "Change Drive Letter"))) {
                canonical = QStringLiteral("change drive letter");
            } else if (sorting) {
                canonical = name;
            } else if (reviewedItem && (name == QLatin1String("movetotrash") || name == QLatin1String("deletefile"))) {
                canonical = name;
            } else if (multiSelectionWithFiles && name == QLatin1String("openwith")
                       && !WinixExplorer::ContextMenu::isOpenWithApplication(*action)) {
                canonical = QStringLiteral("open with");
            } else if (inlineRename) {
                if (name == QLatin1String("edit_clear") || action->icon().name() == QLatin1String("edit-clear")) {
                    canonical = QStringLiteral("clear");
                } else if (action->icon().name() == QLatin1String("edit-redo")) {
                    canonical = QStringLiteral("redo");
                }
            } else if (thisPcBackground || thisPcFolder || thisPcSystem || thisPcLocalDrive || thisPcSidebar) {
                canonical = thisPcCommandKey(*action, canonical);
            } else if (reviewedRoot) {
                canonical = localizedCommandKey(*action, canonical);
            } else if (grouping && action->data().isValid()) {
                // Grouping actions carry a stable role ID even when their text is translated.
                const auto role = action->data().toByteArray();
                canonical = role.isEmpty() ? QStringLiteral("none") : QString::fromLatin1(role);
            } else if (profileName == QLatin1String("location bar")) {
                if (canonical == QLatin1String("copy")) {
                    canonical = QStringLiteral("copy address as text");
                } else if (canonical == QLatin1String("edit")) {
                    canonical = QStringLiteral("edit address");
                }
            } else if (newMenu) {
                const auto icon = action->icon().name();
                if (icon == QLatin1String("folder")) {
                    canonical = QStringLiteral("folder");
                } else if (icon == QLatin1String("text-plain")) {
                    canonical = QStringLiteral("text document");
                }
            }
            if (!lookup.contains(canonical)) {
                lookup.insert(canonical, action);
            }
            if (surface == QLatin1String("F1")) {
                if (canonical == QLatin1String("create shortcuts here")) {
                    setToolTip(*action, localizedLabel(QStringLiteral("Create a desktop shortcut (.desktop) to each original item.")));
                } else if (canonical == QLatin1String("link here")) {
                    setToolTip(*action, localizedLabel(QStringLiteral("Create a filesystem symbolic link to each original item.")));
                }
            }
        }
    }

    QList<QAction *> arranged;
    QList<QAction *> additional;
    QList<QAction *> trailing;
    const bool viewModes = profileName == QLatin1String("view mode");
    QSet<QAction *> assigned;
    bool separate = false;
    bool afterAdditional = false;
    const auto *descending = lookup.value(QStringLiteral("descending"));
    const bool descendingFirst = sorting && descending
        && descending->property(WinixExplorer::SortDirection::descendingFirstProperty).toBool();
    for (const auto entry : profile) {
        const auto rule = entry.toArray();
        if (!rule.isEmpty() && menu.property(WinixExplorer::ContextMenu::variantProperty).toString() != rule.at(1).toString()) {
            continue;
        }
        auto canonical = rule.isEmpty() ? entry.toString() : rule.at(0).toString();
        if (descendingFirst && canonical == QLatin1String("ascending")) {
            canonical = QStringLiteral("descending");
        } else if (descendingFirst && canonical == QLatin1String("descending")) {
            canonical = QStringLiteral("ascending");
        }
        if (canonical == QLatin1String("*")) {
            // Subsequent commands follow the extra actions group, if there is one.
            afterAdditional = true;
            separate = false;
            continue;
        }
        auto &block = afterAdditional ? trailing : arranged;
        if (canonical == QLatin1String("|")) {
            separate = !block.isEmpty();
            continue;
        }
        const auto configuredLabel = labels.value(canonical).toString();
        const auto displayLabel = !configuredLabel.isEmpty() ? configuredLabel
            : !reviewedRoot ? definitions.value(canonical).toString() : QString{};
        auto *action = lookup.value(canonical);
        if (assigned.contains(action)) {
            continue;
        }
        if (action) {
            setLabel(*action, localizedLabel(displayLabel.isEmpty() ? action->text().section(u'\t', 0, 0).remove(u'&') : displayLabel), !displayLabel.isEmpty());
            if (surface == QLatin1String("A1") && canonical == QLatin1String("undo") && action->objectName() == QLatin1String("edit_undo")) {
                const auto state = std::find_if(actionTexts.begin(), actionTexts.end(), [action](const auto &entry) { return entry.action == action; });
                if (state != actionTexts.end()) {
                    state->fileUndo = true;
                }
            }
            rows.insert(action, {viewModes, newMenu});
        } else {
            continue;
        }
        if (separate) {
            auto *separator = new QAction(&menu);
            separator->setSeparator(true);
            inserted.append(separator);
            block.append(separator);
            separate = false;
        }
        block.append(action);
        assigned.insert(action);
    }
    if (arranged.isEmpty() && trailing.isEmpty()) {
        return;
    }

    for (auto *action : initial) {
        original.append(action);
        if (panelMenu && commandKey(*action) == QLatin1String("give access to")) {
            continue;
        }
        if (surface == QLatin1String("A14") && excludedRenameAction(*action)) {
            continue;
        }
        const auto label = newMenu ? comparableLabel(action->text()) : QString{};
        if (!label.isEmpty() && (label == htmlLabel || label == QStringLiteral("html file…"))) {
            continue;
        }
        if (!officeActions.isEmpty() && (action->icon().name().startsWith(QLatin1String("libreoffice-oasis-"))
                                        || action->text().startsWith(QLatin1String("LibreOffice ")))) {
            continue;
        }
        if (!assigned.contains(action) && !action->isSeparator()) {
            if (newMenu) {
                rows.insert(action, {false, true});
                arranged.append(action);
            } else if ((!grouping || action->isVisible()) && (!reviewedRoot || reviewMultipleSelection || action->isVisible())) {
                setLabel(*action, localizedLabel(action->text().section(u'\t', 0, 0).remove(u'&')));
                additional.append(action);
            }
        }
    }

    QList<QAction *> ordered;
    const auto join = [&](const QList<QAction *> &block) {
        if (block.isEmpty()) {
            return;
        }
        if (!ordered.isEmpty()) {
            auto *divider = new QAction(&menu);
            divider->setSeparator(true);
            inserted.append(divider);
            ordered.append(divider);
        }
        ordered.append(block);
    };
    join(arranged);
    join(additional);
    join(trailing);
    attach(menu, ordered);
}

void Layout::restore(QMenu &menu)
{
    restoreTexts();
    if (!original.isEmpty()) {
        QList<QAction *> actions;
        for (auto action : std::as_const(original)) {
            if (action) {
                actions.append(action);
            }
        }
        for (auto *action : menu.actions()) {
            if (!actions.contains(action) && std::none_of(inserted.cbegin(), inserted.cend(), [action](const auto &entry) { return entry == action; })) {
                actions.append(action);
            }
        }
        attach(menu, actions);
    }
    for (auto action : std::as_const(inserted)) {
        if (action) {
            action->deleteLater();
        }
    }
    rows.clear();
    original.clear();
    inserted.clear();
}
}
