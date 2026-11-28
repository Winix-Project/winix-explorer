// SPDX-License-Identifier: GPL-2.0-or-later

#include "winixexplorermainwindow.h"
#include "winixexplorernewfilemenu.h"
#include "trash/recyclebintranslations.h"
#include "winixexplorertabpage.h"
#include "winixexplorertabwidget.h"
#include "winixexplorer_contextmenusettings.h"
#include "winixexplorer_generalsettings.h"
#include "winixexplorerurlnavigator.h"
#include "winixexplorerviewcontainer.h"
#include "menureview.h"
#include "kitemviews/kfileitemmodel.h"
#include "kitemviews/kitemlistcontainer.h"
#include "kitemviews/kitemlistcontroller.h"
#include "kitemviews/kitemlistheader.h"
#include "kitemviews/kitemlistselectionmanager.h"
#include "kitemviews/kitemlistview.h"
#include "kitemviews/private/kitemlistheaderwidget.h"
#include "panels/folders/folderspanel.h"
#include "panels/places/placespanel.h"
#include "statusbar/winixexplorerstatusbar.h"
#include "views/draganddrophelper.h"
#include "plugins/contextmenuhost.h"
#include "views/winixexplorerview.h"
#include "views/viewproperties.h"
#include "views/thispclocation.h"
#include "views/zoomlevelinfo.h"
#include "../../this-pc/src/views/thispcmodel.h"

#include <KActionCollection>
#include <KActionMenu>
#include <KApplicationTrader>
#include <KFileItem>
#include <KFilePlacesModel>
#include <KFileWidget>
#include <KSharedConfig>
#include <KConfigGroup>
#include <KDesktopFile>
#include <KIO/CopyJob>
#include <KIO/DropJob>
#include <KUrlNavigator>
#include <KLocalizedString>
#include <KMessageDialog>
#include <KParts/NavigationExtension>
#include <KParts/ReadOnlyPart>
#include <KPageWidgetItem>
#include <KPluginFactory>
#include <KPluginMetaData>
#include <KPropertiesDialog>

#include <QApplication>
#include <QAccessible>
#include <QAbstractItemView>
#include <QDropEvent>
#include <QFileDialog>
#include <QStandardItemModel>
#include <QTabBar>
#include <QTreeView>
#include <QUrlQuery>
#include <QToolBar>
#include <QToolButton>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QDir>
#include <QImage>
#include <QInputDialog>
#include <QDockWidget>
#include <QFile>
#include <QFileInfo>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QMenu>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QSpinBox>
#include <QStyle>
#include <QTemporaryDir>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QTest>
#include <QTimer>
#include <sys/stat.h>

#include <functional>
#include <optional>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace
{
QString theme;
QString artifacts;
QStringList failures;

void verify(bool condition, const QString &description)
{
    if (!condition) {
        qCritical().noquote() << description;
        failures << description;
    }
}

const ContextMenu::Layout *layoutOf(const QMenu &menu)
{
    return reinterpret_cast<const ContextMenu::Layout *>(menu.property("winixexplorerXplorerMenuLayout").value<quintptr>());
}

QString plain(QString label)
{
    return label.section(u'\t', 0, 0).remove(u'&');
}

QString menuLabel(const char *label)
{
    return i18ndc("winixexplorer-context-menu", "Menu command", label);
}

void verifyLabelInset(const QMenu &menu, const QString &scenario, const QPixmap &pixmap)
{
    const QString label = scenario == u"A1" ? u"View"_s
        : scenario == u"A3-rtl" ? u"Open"_s
        : scenario == u"layout-labels" ? i18ndc("winixexplorer-context-menu", "Menu command", "Open")
        : scenario == u"A1-view-submenu" ? u"Details"_s : QString{};
    if (label.isEmpty()) {
        return;
    }

    for (auto *action : menu.actions()) {
        if (!action->isVisible()
            || plain(action->text()) != label) {
            continue;
        }
        const auto image = pixmap.toImage();
        const auto scale = pixmap.devicePixelRatio();
        const int center = qRound(menu.actionGeometry(action).center().y() * scale);
        const int span = qRound(6 * scale);
        const int start = qRound((scenario == u"A1-view-submenu" ? 24 : 6) * scale);
        const int end = qRound(48 * scale);
        const auto pixel = [&](int offset, int y) {
            return image.pixelColor(menu.isRightToLeft() ? image.width() - 1 - offset : offset, y);
        };

        // Measure the nearest visible text pixel from the leading edge. The submenu's
        // state indicator is contained in the space before the scan begins.
        int ink = end;
        for (int offset = start; offset < end && ink == end; ++offset) {
            for (int y = center - span; y <= center + span; ++y) {
                const auto inkColor = pixel(offset, y);
                const auto background = pixel(qRound(5 * scale), y);
                const int contrast = qAbs(inkColor.red() - background.red()) + qAbs(inkColor.green() - background.green())
                    + qAbs(inkColor.blue() - background.blue());
                if (contrast > 120) {
                    ink = offset;
                    break;
                }
            }
        }
        verify(qAbs(ink - qRound(35 * scale)) <= 3, scenario + u": leading text inset is "_s + QString::number(ink)
                   + u" px at scale "_s + QString::number(scale));
        return;
    }
    verify(false, scenario + u": label for the inset check is missing"_s);
}

void verifyShortcutHintHidden(const QMenu &menu, const QString &scenario, const QPixmap &pixmap)
{
    const QString label = scenario == u"A2" || scenario == u"A3-rtl" ? u"Copy"_s
        : scenario == u"A1-view-submenu" ? u"Details"_s
        : scenario == u"E1" ? u"Select All"_s : QString{};
    if (label.isEmpty()) {
        return;
    }

    for (auto *action : menu.actions()) {
        if (!action->isVisible() || plain(action->text()) != label) {
            continue;
        }
        verify(!action->shortcut().isEmpty() || action->text().contains(u'\t'), scenario + u": no shortcut to test"_s);
        const auto image = pixmap.toImage();
        const auto scale = pixmap.devicePixelRatio();
        const int center = qRound(menu.actionGeometry(action).center().y() * scale);
        const int span = qRound(7 * scale);
        const auto pixel = [&](int offset, int y) {
            return image.pixel(menu.isRightToLeft() ? offset : image.width() - 1 - offset, y);
        };
        for (int y = center - span; y <= center + span; ++y) {
            const auto background = pixel(qRound(5 * scale), y);
            for (int offset = qRound(7 * scale); offset < qRound(38 * scale); ++offset) {
                if (pixel(offset, y) != background) {
                    verify(false, scenario + u": visible shortcut on "_s + label);
                    return;
                }
            }
        }
        return;
    }
    verify(false, scenario + u": action for the shortcut check is missing"_s);
}

QAction *record(QMenu &menu, const QString &scenario, const QString &choose, bool styled)
{
    const auto *review = layoutOf(menu);
    verify(bool(review) == styled, scenario + u": style scope"_s);
    const auto image = menu.grab();
    if (review) {
        verifyLabelInset(menu, scenario, image);
        verifyShortcutHintHidden(menu, scenario, image);
    }
    if (styled) {
        const auto sampled = image.toImage().pixelColor(int(3 * image.devicePixelRatio()), int(image.height() / 2));
        // Without the optional Experience provider the menu follows its palette.
        const QColor expected = menu.palette().color(QPalette::Window);
        verify(sampled == expected, scenario + u": unexpected panel color "_s + sampled.name());
    }
    verify(image.save(artifacts + u"/"_s + theme + u"-"_s + scenario + u".png"_s), scenario + u": saved image"_s);

    QJsonArray rows;
    QAction *chosen = nullptr;
    const auto surface = menu.property(WinixExplorer::ContextMenu::surfaceProperty).toString();
    const auto panelRoot = surface.section(u'.', 0, 0);
    const int panelNumber = panelRoot.startsWith(u'C') ? panelRoot.mid(1).toInt() : 0;
    const bool panelMenu = panelNumber >= 1 && panelNumber <= 10;
    const bool mixedSelection = surface == u"A7";
    const bool searchResult = surface == u"A8";
    const bool recentFile = surface == u"A9.file";
    const bool timelineFile = surface == u"A10";
    const bool multipleSelection = surface == u"A5" || surface == u"A6" || mixedSelection;
    const bool symbolicLink = surface == u"A4";
    auto textViewport = menu.rect();
    const auto menuActions = menu.actions();
    const bool scrolling = std::any_of(menuActions.cbegin(), menuActions.cend(), [&menu](QAction *action) {
        const auto rect = menu.actionGeometry(action);
        return action->isVisible() && !rect.isEmpty() && (rect.top() < 0 || rect.bottom() >= menu.height() - 3);
    });
    if (scrolling) {
        const int margin = menu.style()->pixelMetric(QStyle::PM_MenuScrollerHeight, nullptr, &menu) + 3;
        textViewport.adjust(0, margin, 0, -margin);
    }
    for (auto *action : menu.actions()) {
        const auto source = plain(action->text());
        verify(source != u"Menu", scenario + u": application menu is absent from the context menu"_s);
        if (!action->isVisible()) {
            continue;
        }
        const auto row = review ? review->rows.value(action) : ContextMenu::Row{};
        const auto label = source;
        if (styled && !action->isSeparator()) {
            verify(!label.trimmed().isEmpty(), scenario + u": command has a visible name"_s);
            if (auto *accessible = QAccessible::queryAccessibleInterface(&menu)) {
                bool named = false;
                for (int i = 0; i < accessible->childCount(); ++i) {
                    if (auto *child = accessible->child(i); child && plain(child->text(QAccessible::Name)) == label) {
                        named = true;
                        break;
                    }
                }
                verify(named, scenario + u": accessible command name equals its visible label: "_s + label);
            }
            auto rect = menu.actionGeometry(action).adjusted(32, 0, -6, 0);
            if (menu.isRightToLeft()) {
                rect = menu.actionGeometry(action).adjusted(6, 0, -32, 0);
            }
            const auto pixels = image.toImage();
            const auto scale = image.devicePixelRatio();
            const auto area = QRect(qRound(rect.x() * scale), qRound(rect.y() * scale),
                                    qRound(rect.width() * scale), qRound(rect.height() * scale)).intersected(pixels.rect());
            const bool selected = action->isEnabled() && menu.activeAction() == action;
            const QColor foreground = menu.palette().color(action->isEnabled() ? QPalette::Active : QPalette::Disabled,
                                                            selected ? QPalette::HighlightedText : QPalette::WindowText);
            bool foregroundFound = false;
            bool neutral = true;
            for (int y = area.top(); y <= area.bottom(); ++y) {
                for (int x = area.left(); x <= area.right(); ++x) {
                    const auto pixel = pixels.pixelColor(x, y);
                    const int maximum = std::max({pixel.red(), pixel.green(), pixel.blue()});
                    const int minimum = std::min({pixel.red(), pixel.green(), pixel.blue()});
                    neutral &= maximum - minimum <= 3;
                    foregroundFound |= qAbs(pixel.red() - foreground.red()) <= 20
                        && qAbs(pixel.green() - foreground.green()) <= 20 && qAbs(pixel.blue() - foreground.blue()) <= 20;
                }
            }
            if (textViewport.contains(menu.actionGeometry(action))) {
                // A selected row can use the system's colored highlight fill.
                verify((selected || neutral) && foregroundFound, scenario + u": native enabled/disabled text appearance: "_s + label);
            }
        } else if (styled && action->isSeparator() && action->text().isEmpty()) {
            verify(menu.actionGeometry(action).height() == 0 || menu.actionGeometry(action).height() == 6,
                   scenario + u": thin separator spacing"_s);
        }
        if (styled && scenario.startsWith(u"F1")) {

            verify(!row.showIcon, scenario + u": native labels without command icons"_s);
            verify(label != u"Create shortcuts here", scenario + u": obsolete disabled placeholder is absent"_s);
        }
        if (panelMenu) {

            verify(label != u"Give access to", scenario + u": sharing command removed from C menus"_s);
            if ((panelRoot == u"C1" || panelRoot == u"C2") && (label == u"Show This PC" || label == u"Show Network")) {
                verify(action->isCheckable(), scenario + u": native visibility toggle"_s);
            }
            if (label == u"Pin to Start") verify(action->isEnabled(), scenario + u": Start is a live command"_s);
        }
        if (surface == u"B6" || surface == u"B7") {

            if (label == u"Pin to Start") {
                verify(action->isEnabled(), scenario + u": Start pinning is a live drive command"_s);
            }
            verify(!QStringList{u"Turn BitLocker on"_s, u"Open AutoPlay…"_s, u"Give access to"_s, u"Include in library"_s, u"Create shortcut"_s, u"Format…"_s}.contains(label),
                   scenario + u": removed local-drive placeholder is absent: "_s + label);
            if (label == u"Properties") {
                verify(menu.actions().last() == action, scenario + u": Properties is the final local-drive command"_s);
            }
        }
        if (surface == u"B9") {

            verify(!QStringList{u"Open AutoPlay…"_s, u"Give access to"_s, u"Include in library"_s, u"Format…"_s,
                               u"Create shortcut"_s, u"Unlock Drive…"_s, u"Remove from This PC"_s}.contains(label),
                   scenario + u": rejected/obsolete encrypted-volume command is absent: "_s + label);

            if (label == u"Pin to Places" || label == u"Pin to Start") {
                verify(action->isEnabled(), scenario + u": enabled stable registered-volume pin"_s);
            }
            if (label == u"Properties") {
                verify(menu.actions().last() == action, scenario + u": Properties is the final encrypted-volume command"_s);
            }
        }
        if (surface == u"B3" || surface == u"B4") {

            verify(!QStringList{u"Give access to"_s, u"Include in library"_s, u"Send to"_s, u"Create shortcut"_s}.contains(label),
                   scenario + u": removed This PC folder command is absent: "_s + label);
            if (label == u"Properties") {
                verify(menu.actions().last() == action, scenario + u": Properties is the final command"_s);
            }
        }
        if (surface == u"B5") {

            verify(!QStringList{u"Turn BitLocker on"_s, u"Give access to"_s, u"Format…"_s, u"Create shortcut"_s}.contains(label),
                   scenario + u": removed system-volume placeholder is absent: "_s + label);
            if (label == u"Properties") {
                verify(menu.actions().last() == action, scenario + u": Properties is the final system-volume command"_s);
            }
        }
        if (symbolicLink) {
            verify(label != u"Delete", scenario + u": no combined removal command"_s);
            if (action->objectName() == u"movetotrash" || action->objectName() == u"deletefile") {
                verify(action->isEnabled()
                           && label == (action->objectName() == u"movetotrash" ? menuLabel("Move to Recycle Bin") : menuLabel("Delete Permanently")),
                       scenario + u": enabled native removal action with the shared label and normal foreground"_s);
            }
        }
        if (recentFile || timelineFile) {
            verify(label != u"Activities", scenario + u": Activities is hidden for this reviewed virtual-file surface"_s);

            verify(label != u"Create shortcut" && label != u"Copy Location" && label != u"Delete", scenario + u": no obsolete or placeholder commands"_s);
            if (label == u"Open") {
                verify(rows.isEmpty() && menu.defaultAction() == action, scenario + u": Open is the first default action"_s);
            }
            if (label == u"Forget File") {
                verify(action->isEnabled() && action->parent() && action->parent()->inherits("ForgetFileItemAction"),
                       scenario + u": Forget File is the enabled native KDE action"_s);
            }
            if (scenario == u"A9-read-only" || scenario == u"A10-read-only") {
                verify(label != u"Move to Recycle Bin" && label != u"Delete Permanently", scenario + u": removal obeys original-file permissions"_s);
            }
        }
        verify(label != u"Move to New Folder…" && label != u"Move to New Folder...", scenario + u": Move to New Folder is absent"_s);
        verify(scenario != u"A1"_s || label != u"Activities"_s, u"A1 excludes the KDE Activities plugin"_s);
        if (styled && (surface == u"A1"_s || surface == u"A2"_s || surface == u"A11"_s)) {

        }
        if (surface == u"A2"_s) {
            verify(label != u"Open in Terminal"_s && label != u"Activities"_s && label != u"Delete"_s,
                   scenario + u": removed command "_s + label);
        }
        if (styled && !action->isSeparator()) {
            auto font = action->font().resolve(menu.font());
            font.setBold(menu.defaultAction() == action);
            const int available = menu.actionGeometry(action).width() - 32 - 6 - (action->menu() ? 16 : 0);
            verify(QFontMetrics(font).size(Qt::TextHideMnemonic | Qt::TextSingleLine, label).width() <= available,
                   scenario + u": displayed label fits its row: "_s + label);
        }
        rows.append(QJsonObject{
            {u"label"_s, label}, {u"original"_s, source}, {u"key"_s, action->objectName()},
            {u"enabled"_s, action->isEnabled()}, {u"surface"_s, surface},
            {u"checkable"_s, action->isCheckable()}, {u"checked"_s, action->isChecked()},
            {u"rowHeight"_s, menu.actionGeometry(action).height()}, {u"menuWidth"_s, menu.width()}, {u"submenu"_s, action->menu() != nullptr}, {u"separator"_s, action->isSeparator()},
        });
        if (label == choose || source == choose) {
            chosen = action;
        }
        if ((surface == u"A2" || surface == u"A3" || symbolicLink || multipleSelection || searchResult) && scenario == surface + u"-read-only"_s) {
            verify(label != u"Create shortcut", scenario + u": shortcut creation is hidden in a read-only folder"_s);
            verify(label != u"Move to Recycle Bin" && label != u"Delete Permanently" && label != u"Delete",
                   scenario + u": removal requires write permission"_s);
        }
        if (multipleSelection) {
            verify(label != u"Delete", scenario + u": no generic Delete command"_s);
        }
        if (surface == u"A5"_s) {
            verify(label != u"Edit" && label != u"Print" && label != u"Add to Favourites" && label != u"Give access to" && label != u"Activities",
                   scenario + u": removed and hidden commands are absent"_s);
            verify(!label.startsWith(u"Start a Slideshow"), scenario + u": A5 omits the slideshow action"_s);

            verify(action->objectName() != u"edit_paste" && action->objectName() != u"open_terminal_here",
                   scenario + u": A5 omits Paste and Open Terminal Here"_s);
            verify(label != u"Send to" && !WinixExplorer::ContextMenu::isOpenWithApplication(*action),
                   scenario + u": application suggestions are confined to Open With and Send to is absent"_s);
            if (label == u"Open") {
                verify(rows.size() == 1 && menu.defaultAction() == action, scenario + u": Open appears only at the top"_s);
            }
            if (label == u"Create shortcut") {
                verify(scenario != u"A5-read-only"_s && action->isEnabled(),
                       scenario + u": shortcut is offered as an enabled command in writable folders"_s);
                verify(rows.size() > 1 && rows.at(rows.size() - 2).toObject().value(u"label"_s).toString() == u"Duplicate Here",
                       scenario + u": Create shortcut follows Duplicate Here"_s);
            }
        }
        if (surface == u"A6"_s) {
            verify(label != u"Give access to" && label != u"Send to" && label != u"Activities", scenario + u": removed commands are absent"_s);
            verify(label != u"Start a Slideshow" && action->objectName() != u"edit_paste",
                   scenario + u": A6 omits Slideshow and Paste"_s);
            if (label == u"Create shortcut") {
                verify(scenario != u"A6-read-only"_s && action->isEnabled(),
                       scenario + u": shortcut is offered as an enabled command in writable folders"_s);
            }
        }
        if (mixedSelection) {
            verify(label != u"Edit" && label != u"Print" && label != u"Add to Favourites" && label != u"Give access to"
                       && label != u"Send to" && label != u"Activities" && label != u"Start a Slideshow"
                       && action->objectName() != u"edit_paste" && action->objectName() != u"open_terminal_here",
                   scenario + u": excluded A7 actions are absent"_s);
            verify(!WinixExplorer::ContextMenu::isOpenWithApplication(*action), scenario + u": applications are confined to Open With"_s);
            if (label == u"Open") {
                verify(rows.size() == 1 && menu.defaultAction() == action, scenario + u": one default Open at the top"_s);
            }
            if (label == u"Copy To" || label == u"Move To") {
                verify(action->isEnabled() && action->menu(),
                       scenario + u": destination commands use normal text and keep their live submenus"_s);
            } else {

            }
        }
        if (searchResult) {
            verify(label != u"Edit" && label != u"Print" && label != u"Add to Favourites" && label != u"Give access to"
                       && label != u"Send to" && label != u"Activities" && label != u"Create shortcut" && label != u"Create New"
                       && label != u"Delete", scenario + u": removed A8 commands are absent"_s);
            const auto key = action->property(WinixExplorer::ContextMenu::commandProperty).toString();
            const bool parentLocation = key == u"open location" || key == u"open parent tab" || key == u"open parent window";

            if (parentLocation) {
                verify(action->isEnabled(), scenario + u": parent command keeps its enabled state"_s);
            }
            verify(action->objectName() != u"open_terminal_here" || scenario.startsWith(u"A8-folder"),
                   scenario + u": Terminal follows A2 for files and A3 for folders"_s);
        }
        if (surface == u"A3"_s) {
            verify(label != u"Send to" && label != u"Include in library", scenario + u": removed commands are absent"_s);
            if (action->property(WinixExplorer::ContextMenu::commandProperty).toString() == u"paste") {
                verify(scenario != u"A3" && scenario != u"A3-paste-read-only",
                       scenario + u": paste requires clipboard content and a writable destination"_s);
                verify(label == u"Paste" && action->isEnabled(),
                       scenario + u": Paste is enabled and uses normal text styling"_s);
                verify(rows.size() > 1 && rows.at(rows.size() - 2).toObject().value(u"label"_s).toString() == u"Cut",
                       scenario + u": Paste follows Cut"_s);
            }
        }
    }
    if (scenario == u"A5-open-with-submenu"_s) {
        verify(!rows.isEmpty() && rows.first().toObject().value(u"key"_s).toString() == u"openwith"
                   && rows.first().toObject().value(u"enabled"_s).toBool()
                   && rows.last().toObject().value(u"label"_s).toString() == u"Other Application…",
               scenario + u": suggested application comes first and the application chooser stays available"_s);
    }
    if (scenario == u"A3-slideshow"_s) {
        const bool hasSlideshow = std::any_of(rows.cbegin(), rows.cend(), [](const QJsonValue &entry) {
            const auto row = entry.toObject();
            return row.value(u"label"_s) == u"Start a Slideshow"_s && row.value(u"enabled"_s).toBool();
        });
        verify(!hasSlideshow, scenario + u": slideshow is absent even when the selected folder contains an image"_s);
    }
    if (scenario == u"A9"_s) {
        QStringList labels;
        for (const auto &entry : rows) {
            labels.append(entry.toObject().value(u"label"_s).toString());
        }
        const auto copy = labels.indexOf(u"Copy"_s);
        const auto openingEnd = labels.indexOf(QString{});
        for (const auto &label : {u"Open file location"_s, u"Open file location in new tab"_s, u"Open file location in new window"_s, u"Open in Terminal"_s}) {
            verify(labels.indexOf(label) > 0 && labels.indexOf(label) < openingEnd,
                   scenario + u": opening group contains "_s + label);
        }
        const auto forget = labels.indexOf(u"Forget File"_s);
        verify(forget == openingEnd + 1 && labels.value(forget + 1).isEmpty() && forget + 2 == copy,
               scenario + u": native Forget File occupies its own group between opening and file operations"_s);
        verify(copy > 0 && labels.value(copy - 1).isEmpty()
                   && labels.mid(copy, 4) == QStringList{u"Copy"_s, u"Cut"_s, u"Duplicate Here"_s, u"Rename"_s},
               scenario + u": file operations follow A2 order"_s);
        const auto trash = labels.indexOf(u"Move to Recycle Bin"_s);
        verify(trash > copy && labels.value(trash + 1) == u"Delete Permanently" && labels.value(trash + 2).isEmpty()
                   && labels.value(trash + 3) == u"Copy as path", scenario + u": separate removal commands precede the path group"_s);
        verify(labels.first() == u"Open" && labels.last() == u"Properties" && labels.value(labels.size() - 2).isEmpty(),
               scenario + u": Open and Properties frame the menu"_s);
    }
    if (scenario == u"A9-folder"_s) {
        QStringList labels;
        for (const auto &entry : rows) {
            labels.append(entry.toObject().value(u"label"_s).toString());
        }
        const auto openingEnd = labels.indexOf(QString{});
        const auto terminal = labels.indexOf(u"Open in Terminal"_s);
        const auto forget = labels.indexOf(u"Forget Location"_s);
        const auto copy = labels.indexOf(u"Copy"_s);
        verify(terminal > 0 && terminal < openingEnd, scenario + u": terminal belongs to the opening group"_s);
        verify(forget == openingEnd + 1 && labels.value(forget + 1).isEmpty() && copy == forget + 2,
               scenario + u": native Forget Location is alone in the second group"_s);
        QStringList operations{u"Copy"_s, u"Cut"_s};
        if (labels.contains(u"Paste"_s)) {
            operations.append(u"Paste"_s);
        }
        operations.append({u"Duplicate Here"_s, u"Rename"_s, u"Compress"_s});
        verify(labels.mid(copy, operations.size()) == operations,
               scenario + u": Compress follows Rename in the file operations group"_s);
        const auto removal = copy + operations.size();
        verify(labels.value(removal) == u"Move to Recycle Bin" && labels.value(removal + 1) == u"Delete Permanently" && labels.value(removal + 2).isEmpty(),
               scenario + u": existing removal action follows Compress before the next group"_s);
        verify(!labels.contains(u"Activities"_s), scenario + u": Activities is hidden"_s);
        verify(labels.first() == u"Open" && labels.last() == u"Properties" && labels.value(labels.size() - 2).isEmpty(),
               scenario + u": Properties closes the menu in a separate group"_s);
        for (auto *action : menu.actions()) {
            if (plain(action->text()) == u"Forget Location") {
                verify(action->isEnabled() && action->parent() && action->parent()->inherits("ForgetFileItemAction"),
                       scenario + u": enabled native history action retains its owner, callback and normal foreground"_s);
            }
        }
    }
    if (scenario == u"A10"_s || scenario == u"A10-folder"_s) {
        QStringList labels;
        for (const auto &entry : rows) {
            labels.append(entry.toObject().value(u"label"_s).toString());
        }
        const auto copy = labels.indexOf(u"Copy"_s);
        const auto trash = labels.indexOf(u"Move to Recycle Bin"_s);
        verify(copy > 0 && labels.value(copy - 1).isEmpty() && labels.value(copy + 1) == u"Cut",
               scenario + u": file operations begin with Copy and Cut after the opening group"_s);
        verify(trash > copy && labels.value(trash - 1) == u"Compress" && labels.value(trash + 1) == u"Delete Permanently"
                   && labels.value(trash + 2).isEmpty() && labels.value(trash + 3) == u"Copy as path",
               scenario + u": Compress, Recycle Bin and permanent deletion close the operations group before the path group"_s);
        verify(labels.last() == u"Properties" && labels.value(labels.size() - 2).isEmpty(),
               scenario + u": Properties is in the final separate group"_s);
        verify(!labels.contains(u"Activities"_s) && !labels.contains(u"Forget File"_s),
               scenario + u": no Activities or recent-history-only command"_s);
        for (const auto &key : {u"movetotrash"_s, u"deletefile"_s}) {
            const auto action = std::find_if(rows.cbegin(), rows.cend(), [&key](const QJsonValue &entry) {
                return entry.toObject().value(u"key"_s).toString() == key;
            });
            verify(action != rows.cend() && action->toObject().value(u"enabled"_s).toBool(),
                   scenario + u": enabled native removal with normal foreground: "_s + key);
        }
        if (timelineFile) {
            const auto openingEnd = labels.indexOf(QString{});
            for (const auto &label : {u"Open file location"_s, u"Open file location in new tab"_s, u"Open file location in new window"_s, u"Open in Terminal"_s}) {
                verify(labels.indexOf(label) > 0 && labels.indexOf(label) < openingEnd,
                       scenario + u": follows the A9 opening group: "_s + label);
            }
            verify(labels.first() == u"Open" && labels.value(copy + 2) == u"Duplicate Here" && labels.value(copy + 3) == u"Rename",
                   scenario + u": default Open and file operation labels match A9"_s);
        }
    }
    if (scenario == u"A2"_s) {
        QStringList labels;
        for (const auto entry : rows) {
            labels.append(entry.toObject().value(u"label"_s).toString());
        }
        const auto copy = labels.indexOf(u"Copy"_s);
        const QStringList operations{u"Copy"_s, u"Cut"_s, u"Duplicate Here"_s, u"Create shortcut"_s, u"Rename"_s};
        verify(copy > 0 && labels.at(copy - 1).isEmpty() && labels.mid(copy, operations.size()) == operations,
               u"A2: file operations start together after the opening commands"_s);
        const auto trash = labels.indexOf(u"Move to Recycle Bin"_s);
        verify(trash >= copy + operations.size() && labels.value(trash + 1) == u"Delete Permanently"
                   && labels.value(trash + 2).isEmpty() && labels.value(trash + 3) == u"Copy as path",
               u"A2: Move to Recycle Bin and Delete Permanently close the file operations group in order"_s);
    }
    if (searchResult && (scenario == u"A8" || scenario == u"A8-folder")) {
        QStringList labels;
        for (const auto &entry : rows) {
            labels.append(entry.toObject().value(u"label"_s).toString());
        }
        const auto copy = labels.indexOf(u"Copy"_s);
        const QStringList operations{u"Copy"_s, u"Cut"_s, u"Duplicate Here"_s, u"Rename"_s};
        verify(copy > 0 && labels.at(copy - 1).isEmpty() && labels.mid(copy, operations.size()) == operations,
               scenario + u": A2/A3 command order in the file operations group"_s);
        const auto trash = labels.indexOf(u"Move to Recycle Bin"_s);
        verify(trash > copy && labels.value(trash + 1) == u"Delete Permanently" && labels.value(trash + 2).isEmpty()
                   && labels.value(trash + 3) == u"Copy as path", scenario + u": separate removal commands finish the operations group"_s);
        if (scenario == u"A8-folder") {
            const auto location = labels.indexOf(u"Open folder location"_s);
            verify(location > 0 && labels.value(location - 1) == u"Open in Split View" && labels.value(location + 1) == u"Open with"
                       && !labels.contains(u"Open file location"_s)
                       && !labels.contains(u"Open file location in new tab"_s) && !labels.contains(u"Open file location in new window"_s),
                   scenario + u": folder location is one submenu in the first opening group"_s);
        } else {
            const auto location = labels.indexOf(u"Open file location"_s);
            verify(labels.first() == u"Open" && location > 0 && labels.mid(location, 3) == QStringList{u"Open file location"_s,
                       u"Open file location in new tab"_s, u"Open file location in new window"_s}
                       && location + 3 == labels.indexOf(QString{}) && labels.last() == u"Properties",
                   scenario + u": unified search location labels finish the first opening group"_s);
        }
    }
    if (surface == u"A8.open folder location") {
        QStringList labels;
        for (const auto &entry : rows) {
            const auto row = entry.toObject();
            labels.append(row.value(u"label"_s).toString());
            verify(row.value(u"enabled"_s).toBool(),
                   scenario + u": folder location choices are enabled and use normal foreground"_s);
        }
        verify(labels == QStringList{u"Open"_s, u"Open in new tab"_s, u"Open in new window"_s},
               scenario + u": three location choices in order"_s);
    }
    if (symbolicLink && scenario != u"A4-read-only") {
        QStringList labels;
        for (const auto &entry : rows) {
            labels.append(entry.toObject().value(u"label"_s).toString());
        }
        const auto trash = labels.indexOf(menuLabel("Move to Recycle Bin"));
        verify(trash >= 0 && labels.count(menuLabel("Move to Recycle Bin")) == 1 && labels.count(menuLabel("Delete Permanently")) == 1
                   && labels.value(trash + 1) == menuLabel("Delete Permanently"),
               scenario + u": Recycle Bin and permanent deletion are separate adjacent commands in order"_s);
    }
    if (multipleSelection && scenario == surface) {
        QStringList labels;
        for (const auto &entry : rows) {
            labels.append(entry.toObject().value(u"label"_s).toString());
        }
        const auto compress = labels.indexOf(u"Compress"_s);
        const auto previous = compress >= 0 ? compress : labels.indexOf(u"Rename"_s);
        verify(previous >= 0 && labels.value(previous + 1) == u"Move to Recycle Bin" && labels.value(previous + 2) == u"Delete Permanently"
                   && labels.value(previous + 3).isEmpty(),
               scenario + u": Move to Recycle Bin and Delete Permanently close the file operations group in order"_s);
        for (const auto &[label, key] : {qMakePair(u"Move to Recycle Bin"_s, u"movetotrash"_s), qMakePair(u"Delete Permanently"_s, u"deletefile"_s)}) {
            if (!labels.contains(label)) {
                verify(false, scenario + u": missing "_s + label);
                continue;
            }
            const auto action = rows.at(labels.indexOf(label)).toObject();
            verify(labels.count(label) == 1 && action.value(u"key"_s) == key && action.value(u"enabled"_s).toBool(),
                   scenario + u": enabled native action with normal text for "_s + label);
        }
    }
    if (mixedSelection) {
        QStringList labels;
        for (const auto &entry : rows) {
            labels.append(entry.toObject().value(u"label"_s).toString());
        }
        verify(!labels.isEmpty() && labels.first() == i18ndc("winixexplorer-context-menu", "Menu command", "Open")
                   && labels.last() == i18ndc("winixexplorer-context-menu", "Menu command", "Properties") && labels.value(labels.size() - 2).isEmpty(),
               scenario + u": Open and Properties frame the menu"_s);
        if (scenario == u"A7"_s) {
            const auto copy = labels.indexOf(u"Copy"_s);
            const QStringList operations{u"Copy"_s, u"Cut"_s, u"Duplicate Here"_s, u"Create shortcut"_s, u"Rename"_s};
            verify(copy > 0 && labels.at(copy - 1).isEmpty() && labels.mid(copy, operations.size()) == operations
                       && labels.value(labels.indexOf(u"Delete Permanently"_s) + 2) == u"Copy as path",
                   scenario + u": file operations and path sharing each start in their own group"_s);
        }
        if (scenario == u"A7-with-clipboard"_s) {
            verify(labels.size() >= 5 && labels.last(5) == QStringList{QString{}, u"Copy To"_s, u"Move To"_s, QString{}, u"Properties"_s},
                   scenario + u": pending actions form a group above Properties"_s);
        }
    }
    if (scenario == u"A1-paste"_s || scenario == u"A1-undo"_s || scenario == u"A1-share"_s || scenario == u"A2-shortcut"_s
        || scenario == u"A3-shortcut"_s || scenario == u"A3-share"_s) {
        verify(chosen && review,
               scenario + u": "_s + choose + u" uses the normal text color"_s);
    }
    if (scenario == u"A1-view-submenu"_s || scenario == u"A11-view-submenu"_s) {
        const QStringList expected{u"Extra large icons"_s, u"Large icons"_s, u"Medium icons"_s, u"Small icons"_s,
                                   u"List"_s, u"Details"_s, u"Tiles"_s, u"Content"_s, u"Details Tree"_s};
        QStringList labels;
        for (const auto entry : rows) {
            const auto row = entry.toObject();
            const auto label = row.value(u"label"_s).toString();
            verify(row.value(u"enabled"_s).toBool(),
                   scenario + u": availability of "_s + label);
            labels.append(label);
        }
        verify(labels == expected, scenario + u": layout order matches Ribbon View"_s);
    }
    if (scenario == u"A1-sort-submenu"_s || scenario == u"A1-sort-date-order-submenu"_s || scenario == u"A11-sort-submenu"_s) {
        QStringList labels;
        for (const auto entry : rows) {
            const auto row = entry.toObject();
            const bool separator = row.value(u"separator"_s).toBool();
            const auto label = row.value(u"label"_s).toString();

            labels.append(separator ? u"|"_s : label);
        }
        QStringList criteria{u"Name"_s, u"Type"_s, u"Size"_s, u"|"_s, u"Date modified"_s, u"Date created"_s, u"Date accessed"_s,
                             u"|"_s, u"Tags"_s, u"Rating"_s, u"Comment"_s, u"|"_s,
                             u"Document"_s, u"Image"_s, u"Audio"_s, u"Video"_s, u"Other"_s};
        if (scenario == u"A11-sort-submenu"_s) {
            criteria.insert(4, u"Date deleted"_s);
        }
        const bool dateOrder = scenario == u"A1-sort-date-order-submenu"_s || scenario == u"A11-sort-submenu"_s;
        const QStringList tail{u"|"_s, dateOrder ? u"Newest First"_s : u"A-Z"_s, dateOrder ? u"Oldest First"_s : u"Z-A"_s,
                               u"|"_s, u"Folders First"_s, u"Hidden Files Last"_s};
        verify(labels.mid(0, criteria.size()) == criteria, scenario + u": first sort criteria and date labels"_s);
        verify(labels.count(u"|"_s) == 5 && labels.size() == criteria.size() + tail.size()
                   && labels.mid(labels.size() - tail.size()) == tail,
               scenario + u": six logical groups separated by thin lines"_s);
    }
    if (scenario == u"A1-group-submenu"_s || scenario == u"A11-group-submenu"_s) {
        QStringList expected{u"None"_s, u"|"_s, u"Name"_s, u"Type"_s, u"File Extension"_s, u"Size"_s, u"|"_s,
                                   u"Date deleted"_s, u"Date modified"_s, u"Date created"_s, u"Date accessed"_s, u"|"_s,
                                   u"Tags"_s, u"Rating"_s};
        if (scenario == u"A1-group-submenu"_s) {
            expected.removeAll(u"Date deleted"_s);
        }
        QStringList labels;
        for (const auto entry : rows) {
            const auto row = entry.toObject();
            if (row.value(u"separator"_s).toBool()) {
                labels.append(u"|"_s);
                continue;
            }
            const auto label = row.value(u"label"_s).toString();
            verify(row.value(u"enabled"_s).toBool(),
                   scenario + u": approved and enabled "_s + label);
            labels.append(label);
        }
        verify(labels == expected, scenario + u": all grouping commands appear in order"_s);
    }
    if (scenario == u"A1-new-submenu"_s) {
        const QStringList expected{u"Folder"_s, u"|"_s, u"Text Document"_s, u"Word Document (.docx)"_s,
                                   u"PowerPoint Presentation (.pptx)"_s, u"Excel Worksheet (.xlsx)"_s};
        QStringList labels;
        for (const auto entry : rows) {
            const auto row = entry.toObject();
            const bool separator = row.value(u"separator"_s).toBool();
            const auto label = separator ? u"|"_s : row.value(u"label"_s).toString();
            verify(row.value(u"enabled"_s).toBool(),
                   scenario + u": normal availability of "_s + label);
            verify(label != u"Shortcut" && label != u"Bitmap image" && label != u"Compressed (zipped) Folder",
                   scenario + u": removed placeholder is absent "_s + label);
            verify(!label.startsWith(u"LibreOffice "), scenario + u": LibreOffice template is absent "_s + label);
            verify(label != u"HTML File...", scenario + u": built-in HTML template is absent"_s);
            labels.append(label);
        }
        verify(labels.mid(0, expected.size()) == expected && labels.count(u"|"_s) == 1,
               scenario + u": creation order and single thin separator"_s);
        verify(labels.contains(u"Empty File..."), scenario + u": empty file template remains available"_s);
    }
    if (surface == u"A13") {
        QStringList expected{u"Size Column to Fit"_s, u"Size All Columns to Fit"_s, {}, u"Name"_s, u"Type"_s, u"Size"_s, u"Path"_s, u"Permissions"_s, {},
            u"Date modified"_s, u"Date created"_s, u"Date accessed"_s, {}, u"Tags"_s, u"Rating"_s, u"Comment"_s, {},
            u"Document"_s, u"Image"_s, u"Audio"_s, u"Video"_s, u"Other"_s, {},
            u"Automatic Column Widths"_s, u"Custom Column Widths"_s};
        if (scenario.startsWith(u"A13-trash")) {
            expected.insert(expected.indexOf(u"Date modified"_s), u"Date deleted"_s);
        }
        for (auto *action : menu.actions()) {
            if (action->data().toByteArray() == "text") {
                verify(action->isCheckable() && action->isChecked() && !action->isEnabled(), scenario + u": Name is checked and cannot be hidden"_s);
            }
        }
        QStringList labels;
        for (const auto &entry : rows) {
            const auto row = entry.toObject();
            labels.append(row.value(u"label"_s).toString());

        }
        verify(labels == expected, scenario + u": sizing, basic columns, dates, annotations, metadata and width modes in order"_s);
    } else if (surface.startsWith(u"A13.")) {
        for (const auto &entry : rows) {
            const auto row = entry.toObject();
            verify(row.value(u"label"_s).toString() != u"Permissions", scenario + u": Permissions appears only in the root column menu"_s);

        }
    }
    if (surface == u"B9") {
        QStringList labels;
        for (const auto &entry : rows) {
            const auto row = entry.toObject();
            if (!row.value(u"separator"_s).toBool()) labels.append(row.value(u"label"_s).toString());
        }
        const bool locked = menu.property(WinixExplorer::ContextMenu::variantProperty).toString() == u"locked";
        const QStringList opening = locked
            ? QStringList{u"Unlock and Open…"_s, u"Unlock and Open in New Tab…"_s, u"Unlock and Open in New Window…"_s}
            : QStringList{u"Open"_s, u"Open in New Tab"_s, u"Open in New Window"_s};
        verify(labels.mid(0, 3) == opening, scenario + u": state-specific opening commands come first"_s);
        verify(!labels.contains(u"Remove from This PC"_s) && labels.contains(u"Lock Volume"_s) == !locked,
               scenario + u": encryption management follows the actual lock state"_s);
        verify(labels.contains(u"Pin to Places"_s) && labels.contains(u"Properties"_s),
               scenario + u": pinning and properties are available in both lock states"_s);
        verify(std::none_of(labels.cbegin(), labels.cend(), [](const QString &label) { return label.contains(u"Partition Manager"); }),
               scenario + u": no alternative formatting/partition-editing command"_s);
    }
    if (surface == u"B12") {
        QStringList labels;
        for (auto *action : menu.actions()) {
            if (!action->isVisible()) continue;
            if (action->isSeparator()) {

                labels.append(u"|"_s);
                continue;
            }
            const auto label = plain(action->text());
            labels.append(label);
            verify(action->isEnabled(),
                   scenario + u": enabled B12 command with normal text color: "_s + label);
            if (label == u"Open") verify(menu.defaultAction() == action, scenario + u": Open remains default"_s);
            if (label == u"Hide") verify(action->isEnabled() && action->isCheckable(), scenario + u": Hide changes the individual bookmark"_s);
        }
        verify(labels.mid(0, 5) == QStringList{u"Open"_s, u"Open in New Tab"_s, u"Open in New Window"_s, u"Open in Split View"_s, u"|"_s},
               scenario + u": all opening commands form the first group"_s);
        verify(labels.last() == u"Properties" && labels.value(labels.size() - 2) == u"|", scenario + u": Properties forms the final group"_s);
        verify(labels.contains(u"Hide"_s) && labels.contains(u"Hide Section"_s), scenario + u": native visibility commands remain"_s);
        verify(!labels.contains(u"Manage"_s) && !labels.contains(u"Add a network location"_s),
               scenario + u": rejected reference commands are absent"_s);
    }
    if (surface == u"C3" || surface == u"C4" || surface == u"C5") {
        QStringList labels;
        for (const auto &entry : rows) {
            const auto row = entry.toObject();
            if (!row.value(u"separator"_s).toBool()) labels.append(row.value(u"label"_s).toString());
        }
        verify(labels.mid(0, 3) == QStringList{u"Open"_s, u"Open in New Tab"_s, u"Open in New Window"_s}, scenario + u": opening group comes first"_s);
        if (labels.contains(u"Open in Split View"_s)) verify(labels.indexOf(u"Open in Split View"_s) == 3, scenario + u": available Split View follows the other opening commands"_s);
        if (labels.contains(u"Properties"_s)) verify(labels.last() == u"Properties", scenario + u": Properties is last"_s);
        if (scenario == u"C3-unsupported" || scenario == u"C3-no-start") verify(!labels.contains(u"Pin to Start"_s), scenario + u": unavailable pin is omitted"_s);
    }
    QFile output(artifacts + u"/"_s + theme + u"-"_s + scenario + u".json"_s);
    if (output.open(QIODevice::WriteOnly)) {
        output.write(QJsonDocument(rows).toJson());
    }
    return chosen;
}

void open(const QString &scenario, const std::function<void()> &show, const QString &choose = {}, bool styled = true,
          std::optional<Qt::LayoutDirection> direction = {}, bool submenu = false, const QString &chooseChild = {})
{
    QObject guard;
    bool found = false;
    bool openedSubmenu = false;
    QPointer<QMenu> pendingParent;
    QPointer<QMenu> pendingChild;
    const auto activate = [&](QMenu &menu, QAction *action, const QString &label) {
        if (!action || !action->isEnabled() || action->menu()) {
            verify(false, scenario + u": missing active leaf "_s + label);
            menu.close();
            return;
        }
        bool triggered = false;
        const auto signal = QObject::connect(action, &QAction::triggered, &guard, [&triggered] { triggered = true; });
        menu.setActiveAction(action);
        QTest::keyClick(&menu, Qt::Key_Return);
        QObject::disconnect(signal);
        verify(triggered, scenario + u": chosen action never triggered "_s + label);
    };
    auto inspect = [&] {
        if (pendingChild && pendingChild->isVisible() && !openedSubmenu) {
            openedSubmenu = true;
            auto *childAction = record(*pendingChild, scenario + u"-submenu"_s, chooseChild, styled);
            if (pendingParent) {
                qInfo() << scenario << "parent" << pendingParent->geometry() << "submenu" << pendingChild->geometry();
            }
            if (chooseChild.isEmpty()) {
                pendingChild->close();
            } else {
                activate(*pendingChild, childAction, chooseChild);
            }
            if (pendingParent) pendingParent->close();
            return;
        }
        auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (!menu || found) {
            return;
        }
        found = true;
        if (direction) {
            menu->setLayoutDirection(*direction);
        }
        auto *action = record(*menu, scenario, choose, styled);
        if (choose.isEmpty()) {
            menu->close();
        } else if (submenu && action && action->menu()) {
            pendingParent = menu;
            pendingChild = action->menu();
            menu->setActiveAction(action);
            QTest::keyClick(menu, Qt::Key_Right);
        } else {
            activate(*menu, action, choose);
        }
    };
    QTimer timer(&guard);
    QObject::connect(&timer, &QTimer::timeout, &guard, inspect);
    timer.start(40);
    QTimer::singleShot(3000, &guard, [&] {
        if (auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget())) {
            menu->close();
        }
    });
    show();
    if (!found) {
        QTest::qWait(180);
        inspect();
    }
    verify(found, scenario + u": no context popup"_s);
    if (submenu) {
        verify(QTest::qWaitFor([&] {
            inspect();
            return openedSubmenu;
        }, 3000), scenario + u": submenu opened with the keyboard"_s);
    }
    QTest::qWait(50);
}

void context(QWidget &widget, QPoint pos = {})
{
    if (pos.isNull()) {
        pos = widget.rect().center();
    }
    QContextMenuEvent event(QContextMenuEvent::Mouse, pos, widget.mapToGlobal(pos));
    QApplication::sendEvent(&widget, &event);
}

bool waitFor(const std::function<bool()> &predicate)
{
    for (auto attempts = 0; attempts < 100; ++attempts) {
        if (predicate()) {
            return true;
        }
        QTest::qWait(25);
    }
    return predicate();
}

void fixture(QFile &file)
{
    verify(file.open(QIODevice::WriteOnly), u"create fixture"_s);
    file.write("context menu fixture\n");
    file.close();
}

KFileItem recentFileItem(const KFileItem &source)
{
    auto entry = source.entry();
    entry.replace(KIO::UDSEntry::UDS_NAME, source.name() + u"-0"_s);
    entry.replace(KIO::UDSEntry::UDS_FILE_TYPE, source.isDir() ? S_IFDIR : S_IFREG);
    entry.replace(KIO::UDSEntry::UDS_ACCESS, source.permissions());
    entry.replace(KIO::UDSEntry::UDS_MIME_TYPE, source.mimetype());
    entry.replace(KIO::UDSEntry::UDS_LOCAL_PATH, source.localPath());
    entry.replace(KIO::UDSEntry::UDS_TARGET_URL, source.url().toString());
    entry.replace(KIO::UDSEntry::UDS_URL, QString{});
    return KFileItem(entry, QUrl(source.isDir() ? u"recentlyused:/locations"_s : u"recentlyused:/files"_s), false, true);
}
}

#include "cpanelchecks.h"
#include "dropmenuchecks.h"
#include "layoutchecks.h"
#include "hostedmenuchecks.h"
#include "removalchecks.h"

int main(int argc, char **argv)
{
    WinixExplorer::RecycleBin::initializeTranslations();
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName(u"winixexplorer"_s);
    app.setDesktopFileName(u"org.winix.Explorer"_s);
    KLocalizedString::setApplicationDomain("winixexplorer");
    theme = qEnvironmentVariable("WINIX_MENU_THEME");
    artifacts = qEnvironmentVariable("WINIX_MENU_ARTIFACTS");
    auto palette = app.palette();
    palette.setColor(QPalette::Window, theme == u"dark" ? QColor("#191919") : QColor("#ffffff"));
    palette.setColor(QPalette::WindowText, theme == u"dark" ? Qt::white : Qt::black);
    palette.setColor(QPalette::Disabled, QPalette::WindowText, theme == u"dark" ? QColor("#969696") : QColor("#808080"));
    app.setPalette(palette);
    app.clipboard()->setMimeData(new QMimeData);
    WinixExplorer::ContextMenu::install(app);
    if (qEnvironmentVariableIsSet("WINIX_HOSTED_MENUS_ONLY")) {
        return checkHostedMenus(app);
    }
    if (qEnvironmentVariableIsSet("WINIX_MENU_LAYOUT_ONLY")) {
        return checkMenuLayout(app);
    }
    if (qEnvironmentVariableIsSet("WINIX_DROP_MENUS_ONLY")) {
        return checkDropMenus(app);
    }
    if (qEnvironmentVariableIsSet("WINIX_PLACES_VISIBILITY_PHASE")) {
        return checkPlacesVisibility();
    }
    if (qEnvironmentVariableIsSet("WINIX_C_PANELS_ONLY")) {
        return checkCPanels(app);
    }

    const auto serviceMenuConfig = KSharedConfig::openConfig(u"kservicemenurc"_s, KConfig::NoGlobals);
    serviceMenuConfig->group(u"Show"_s).writeEntry("forgetfileitemaction", true);
    serviceMenuConfig->sync();

    QTemporaryDir directory;
    const auto root = directory.path();
    QDir(root).mkdir(u"Folder"_s);
    QDir(root).mkdir(u"Destination"_s);
    QFile first(root + u"/Alpha.txt"_s);
    QFile second(root + u"/Beta.txt"_s);
    fixture(first);
    fixture(second);
    const auto imagePath = QDir(root).filePath(u"Mixed selection.png"_s);
    const auto secondImagePath = QDir(root).filePath(u"Second image.png"_s);
    QImage mixedTypeImage(8, 8, QImage::Format_RGB32);
    mixedTypeImage.fill(Qt::blue);
    verify(mixedTypeImage.save(imagePath), u"create image fixture for mixed file types"_s);
    verify(mixedTypeImage.save(secondImagePath), u"create a second image for A5"_s);
    const auto folder = QUrl::fromLocalFile(root + u"/Folder"_s);
    const auto destination = QUrl::fromLocalFile(root + u"/Destination"_s);
    const auto url = QUrl::fromLocalFile(root);
    const KFileItem file(QUrl::fromLocalFile(first.fileName()));
    const KFileItem otherFile(QUrl::fromLocalFile(second.fileName()));
    const KFileItem imageFile(QUrl::fromLocalFile(imagePath));
    const KFileItem secondImageFile(QUrl::fromLocalFile(secondImagePath));
    const KFileItem folderItem(folder);
    const KFileItem destinationItem(destination);

    GeneralSettings::self()->setLockPanels(false);
    if (qEnvironmentVariableIsSet("WINIX_RECYCLE_BIN_DATE_ONLY")) {
        GeneralSettings::self()->setGlobalViewProps(!qEnvironmentVariableIsSet("WINIX_RECYCLE_BIN_PER_FOLDER"));
        GeneralSettings::self()->save();
    }
    GeneralSettings::self()->setShowStatusBar(GeneralSettings::EnumShowStatusBar::FullWidth);
    KSharedConfig::openConfig()->group(u"This PC Added Folders"_s)
        .writeEntry(u"context-menu-fixture"_s, QStringList{folder.toLocalFile(), u"Added folder fixture"_s, u"folder"_s});
    WinixExplorerMainWindow window;
    window.resize(1050, 720);
    window.openDirectories({url}, false);
    window.show();
    verify(QTest::qWaitForWindowExposed(&window), u"window is exposed"_s);
    QTest::qWait(650);
    const auto popup = [&](const KFileItem &item, const KFileItemList &selection) {
        auto *active = window.activeViewContainer();
        active->view()->requestContextMenu(window.mapToGlobal(QPoint(320, 280)), item, selection, active->url());
    };
    const auto select = [&](const KFileItemList &items) {
        // Parent-tab actions queue activation and view restoration. Let those
        // complete before selecting in the current container.
        QTest::qWait(150);
        auto *current = window.activeViewContainer()->view();
        auto *controller = current->findChild<KItemListContainer *>()->controller();
        auto *model = qobject_cast<KFileItemModel *>(controller->model());
        KItemSet indexes;
        for (const auto &item : items) {
            const bool exists = waitFor([&] { return model->index(item.url()) >= 0; });
            verify(exists, u"fixture visible in model: "_s + item.url().toDisplayString()
                               + u" at "_s + current->url().toDisplayString());
            if (exists) {
                indexes.insert(model->index(item.url()));
            }
        }
        auto *selection = controller->selectionManager();
        selection->endAnchoredSelection();
        selection->setSelectedItems(indexes);
        if (!indexes.isEmpty()) {
            selection->setCurrentItem(indexes.first());
        }
        QTest::qWait(130);
        verify(current == window.activeViewContainer()->view() && current->selectedItems().size() == items.size(),
               u"fixture selection at "_s + current->url().toDisplayString());
    };

    const auto checkCopiedPaths = [&](const KFileItemList &items, const QString &scenario) {
        QStringList expected;
        for (const KFileItem &item : items) {
            expected.append(item.localPath().isEmpty() ? item.url().toDisplayString() : item.localPath());
        }
        expected.sort();
        auto actual = app.clipboard()->text().split(u'\n');
        actual.sort();
        verify(actual == expected, scenario + u": clipboard contains exactly one path per selected item"_s);
    };

    if (qEnvironmentVariableIsSet("WINIX_MENU_REMOVAL_ONLY")) {
        checkRemovalMenus(window, root, popup, select, checkCopiedPaths);
        qInfo() << "Failures" << failures.size();
        return failures.isEmpty() ? 0 : 1;
    }

    if (qEnvironmentVariableIsSet("WINIX_RECYCLE_BIN_DATE_ONLY")) {
        const bool styled = !qEnvironmentVariableIsSet("WINIX_NO_STYLE");
        auto *actions = window.actionCollection();
        auto *sortDeleted = actions->action(u"sort_by_deletiontime"_s);
        const auto groupAction = [&](const QString &menuName) -> QAction * {
            auto *menu = actions->action(menuName);
            if (menu && menu->menu()) {
                for (auto *criterion : menu->menu()->actions()) {
                    if (criterion->data().toByteArray() == "deletiontime") {
                        return criterion;
                    }
                }
            }
            return nullptr;
        };
        auto *groupDeleted = groupAction(u"group_by"_s);
        verify(sortDeleted && groupDeleted, u"Recycle Bin: native deletion-time actions exist"_s);
        if (!sortDeleted || !groupDeleted) {
            return 1;
        }
        verify(!sortDeleted->isVisible() && !groupDeleted->isVisible(), u"Recycle Bin: Date deleted is hidden in ordinary folders"_s);
        open(styled ? u"A1-sort"_s : u"Native-local-sort"_s, [&] { popup({}, {}); }, u"Sort By"_s, styled, {}, true);
        open(styled ? u"A1-group"_s : u"Native-local-group"_s, [&] { popup({}, {}); }, u"Group By"_s, styled, {}, true);

        const QString trash = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/Trash"_s;
        verify(QDir().mkpath(trash + u"/files"_s) && QDir().mkpath(trash + u"/info"_s), u"Recycle Bin: isolated trash directories"_s);
        const auto today = QDate::currentDate().startOfDay();
        const QList<QDateTime> dates{today.addDays(-90).addSecs(40000), today.addDays(-1).addSecs(40000),
                                    today.addSecs(40000), today.addSecs(50000)};
        QStringList keys;
        const auto cleanup = qScopeGuard([&] {
            for (const auto &key : keys) {
                const auto filePath = trash + u"/files/"_s + key;
                if (QFileInfo(filePath).isDir()) {
                    QDir(filePath).removeRecursively();
                } else {
                    QFile::remove(filePath);
                }
                QFile::remove(trash + u"/info/"_s + key + u".trashinfo"_s);
            }
        });
        for (int index = 0; index < dates.size(); ++index) {
            const auto key = (index == 3 ? u"."_s : QString{}) + QFileInfo(root).fileName() + QString::number(index);
            keys.append(key);
            const auto filePath = trash + u"/files/"_s + key;
            if (index == 0) {
                verify(QDir().mkdir(filePath), u"Recycle Bin: create older deleted folder"_s);
            } else {
                QFile item(filePath);
                fixture(item);
                verify(item.open(QIODevice::ReadWrite), u"Recycle Bin: open modification-time fixture"_s);
                verify(item.setFileTime(today.addDays(-index), QFileDevice::FileModificationTime), u"Recycle Bin: set modification dates opposite to deletion dates"_s);
            }
            QFile info(trash + u"/info/"_s + key + u".trashinfo"_s);
            verify(info.open(QIODevice::WriteOnly), u"Recycle Bin: write trash metadata"_s);
            info.write("[Trash Info]\nPath=" + QUrl::toPercentEncoding(root + u"/"_s + key, "/")
                       + "\nDeletionDate=" + dates.at(index).toString(Qt::ISODate).toUtf8() + '\n');
        }

        const auto trashUrl = QUrl(u"trash:/"_s);
        window.changeUrl(trashUrl);
        auto *view = window.activeViewContainer()->view();
        auto *model = qobject_cast<KFileItemModel *>(view->findChild<KItemListContainer *>()->controller()->model());
        model->setNameFilter(u"*"_s + QFileInfo(root).fileName() + u"*"_s);
        view->setHiddenFilesShown(true);
        view->reload();
        verify(waitFor([&] { return view->url() == trashUrl && model->count() == dates.size(); }), u"Recycle Bin: KIO loaded all dated fixtures"_s);
        verify(view->sortRole() == "deletiontime" && view->sortOrder() == Qt::DescendingOrder,
               u"Recycle Bin: defaults use deletion time, newest first"_s);
        verify(sortDeleted->isVisible() && groupDeleted->isVisible() && plain(sortDeleted->text()) == u"Date deleted" && plain(groupDeleted->text()) == u"Date deleted",
               u"Recycle Bin: both native menus expose Date deleted"_s);
        auto *sortMenu = actions->action(u"sort"_s)->menu();
        const auto sortEntries = sortMenu->actions();
        const auto firstVisible = std::find_if(sortEntries.cbegin(), sortEntries.cend(), [](const QAction *action) {
            return action->isVisible() && !action->isSeparator();
        });
        verify(firstVisible != sortEntries.cend() && (*firstVisible)->data().toByteArray() == "text"
                   && sortEntries.contains(sortDeleted) && sortDeleted->isChecked(),
               u"Recycle Bin: Name is first and the original Date deleted criterion is initially checked"_s);
        if (auto *ribbonDeleted = groupAction(u"ribbon_group_by"_s)) {
            verify(ribbonDeleted == groupDeleted && ribbonDeleted->isVisible(), u"Recycle Bin: Ribbon shares the visible grouping action"_s);
        }
        view->setHiddenFilesShown(true);
        const auto newestFirst = [&] {
            if (model->count() != dates.size()) {
                return false;
            }
            for (int index = 0; index < dates.size(); ++index) {
                const auto expected = dates.at(dates.size() - 1 - index);
                if (model->data(index).value("deletiontime").toDateTime() != expected
                    || QDateTime::fromString(model->fileItem(index).entry().stringValue(KIO::UDSEntry::UDS_EXTRA + 1), Qt::ISODate) != expected) {
                    return false;
                }
            }
            return true;
        };
        verify(waitFor(newestFirst), u"Recycle Bin: actual KIO DeletionDate controls chronological order across hidden files and folders"_s);
        view->setSortRole("text");
        view->setSortOrder(Qt::AscendingOrder);
        view->setSortFoldersFirst(true);
        view->setSortHiddenLast(true);
        open(u"RecycleBin-sort-activation"_s, [&] { popup({}, {}); }, u"Sort By"_s, styled, {}, true, u"Date deleted"_s);
        verify(view->sortRole() == "deletiontime" && view->sortOrder() == Qt::DescendingOrder && waitFor(newestFirst),
               u"Recycle Bin: selecting Date deleted restores newest-first chronological sorting"_s);
        open(styled ? u"A11-sort"_s : u"Native-trash-sort"_s, [&] { popup({}, {}); }, u"Sort By"_s, styled, {}, true);
        open(u"RecycleBin-order"_s, [&] { popup({}, {}); }, u"Sort By"_s, styled, {}, true, u"Oldest First"_s);
        verify(waitFor([&] { return model->data(0).value("deletiontime").toDateTime() == dates.first(); }),
               u"Recycle Bin: user can reverse deletion-time sorting"_s);
        open(u"RecycleBin-sort-reset"_s, [&] { popup({}, {}); }, u"Sort By"_s, styled, {}, true, u"Date deleted"_s);
        open(u"RecycleBin-group-activation"_s, [&] { popup({}, {}); }, u"Group By"_s, styled, {}, true, u"Date deleted"_s);
        verify(view->groupRole() == "deletiontime" && view->sortRole() == "deletiontime" && waitFor(newestFirst),
               u"Recycle Bin: deletion-time grouping preserves newest-first sorting"_s);
        verify(model->groups() == QList<QPair<int, QVariant>>{{0, u"Today"_s}, {2, u"Yesterday"_s}, {3, u"Older"_s}},
               u"Recycle Bin: groups use actual deletion dates, newest group first"_s);
        open(styled ? u"A11-group"_s : u"Native-trash-group"_s, [&] { popup({}, {}); }, u"Group By"_s, styled, {}, true);
        view->setSortRole("text");
        groupDeleted->trigger();
        verify(view->groupRole() == "deletiontime" && view->sortRole() == "text", u"Recycle Bin: grouping remains independent of item sorting"_s);
        open(u"RecycleBin-sort-final"_s, [&] { popup({}, {}); }, u"Sort By"_s, styled, {}, true, u"Date deleted"_s);
        {
            ViewProperties saved(trashUrl);
            saved.setAutoSaveEnabled(false);
            verify(saved.sortRole() == "deletiontime" && saved.sortOrder() == Qt::DescendingOrder,
                   u"Recycle Bin: saved properties retain deletion-time defaults"_s);
        }
        view->setVisibleRoles({"text"});
        view->setViewMode(WinixExplorerView::IconsView);
        verify(waitFor(newestFirst), u"Recycle Bin: sorting and grouping work without a visible deletion-time column"_s);
        window.changeUrl(url);
        model->setNameFilter({});
        verify(waitFor([&] { return view->url() == url && !sortDeleted->isVisible() && !groupDeleted->isVisible(); }),
               u"Recycle Bin: Date deleted disappears after navigating back"_s);
        if (auto *ribbonDeleted = groupAction(u"ribbon_group_by"_s)) {
            verify(!ribbonDeleted->isVisible(), u"Recycle Bin: Ribbon hides Date deleted after navigation"_s);
        }
        open(u"RecycleBin-local-sort"_s, [&] { popup({}, {}); }, u"Sort By"_s, styled, {}, true);
        open(u"RecycleBin-local-group"_s, [&] { popup({}, {}); }, u"Group By"_s, styled, {}, true);
        qInfo() << "Failures" << failures.size();
        return failures.isEmpty() ? 0 : 1;
    }

    if (qEnvironmentVariableIsSet("WINIX_A13_ONLY")) {
        auto *view = window.activeViewContainer()->view();
        view->setViewMode(WinixExplorerView::DetailsView);
        view->setVisibleRoles({"text", "size", "type"});
        QTest::qWait(200);
        auto *container = view->findChild<KItemListContainer *>();
        auto *itemView = container->controller()->view();
        auto *columnsMenu = qobject_cast<KActionMenu *>(window.actionCollection()->action(u"additional_info"_s));
        verify(columnsMenu, u"Add columns: native action menu is available"_s);
        if (columnsMenu) {
            const auto actions = columnsMenu->menu()->actions();
            verify(actions.size() >= 3 && actions.at(0)->data().toByteArray() == "type"
                       && actions.at(1)->data().toByteArray() == "size" && actions.at(2)->data().toByteArray() == "permissions",
                   u"Add columns: Type, Size and Permissions are consecutive root choices"_s);
            auto *permissions = window.actionCollection()->action(u"show_permissions"_s);
            verify(permissions && permissions->isCheckable() && !permissions->isChecked(), u"Add columns: Permissions starts optional and unchecked"_s);
            if (permissions) {
                permissions->trigger();
                verify(itemView->visibleRoles().contains("permissions"), u"Add columns: native action shows Permissions"_s);
                permissions->trigger();
                verify(!itemView->visibleRoles().contains("permissions"), u"Add columns: native action hides Permissions"_s);
            }
        }
        auto *header = itemView->header();
        auto *graphics = qobject_cast<QGraphicsView *>(container->viewport());
        KItemListHeaderWidget *headerWidget = nullptr;
        for (auto *item : graphics->scene()->items()) {
            if (auto *candidate = dynamic_cast<KItemListHeaderWidget *>(item)) {
                headerWidget = candidate;
                break;
            }
        }
        verify(headerWidget, u"A13: real header widget is available"_s);
        if (!headerWidget) {
            return 1;
        }
        const auto pointFor = [&](const QByteArray &role) {
            auto physicalColumns = headerWidget->columns();
            if (headerWidget->layoutDirection() == Qt::RightToLeft) {
                std::reverse(physicalColumns.begin(), physicalColumns.end());
            }
            qreal total = header->leftPadding() + header->rightPadding();
            for (const auto &column : physicalColumns) {
                total += header->columnWidth(column);
            }
            qreal x = header->leftPadding() - headerWidget->offset();
            if (headerWidget->layoutDirection() == Qt::RightToLeft) {
                x += qMax(qreal(0), headerWidget->size().width() - total);
            }
            for (const auto &column : physicalColumns) {
                if (column == role) {
                    x += header->columnWidth(column) / 2;
                    break;
                }
                x += header->columnWidth(column);
            }
            return graphics->viewport()->mapToGlobal(graphics->mapFromScene(headerWidget->mapToScene(QPointF(x, headerWidget->size().height() / 2))));
        };
        const auto showHeader = [&](const QPoint &position) {
            QMetaObject::invokeMethod(view, "slotHeaderContextMenuRequested", Qt::DirectConnection, Q_ARG(QPointF, QPointF(position)));
        };
        const auto customWidths = [&] {
            header->setAutomaticColumnResizing(false);
            header->setColumnWidths({{"text", 340}, {"size", 340}, {"type", 340}});
            QTest::qWait(120);
        };
        const auto fitOne = [&](const QByteArray &role, const QString &scenario) {
            QHash<QByteArray, qreal> before;
            for (const auto &column : itemView->visibleRoles()) {
                before.insert(column, header->columnWidth(column));
            }
            const auto preferred = qMax(headerWidget->minimumColumnWidth(), qreal(qCeil(header->preferredColumnWidth(role))));
            const auto position = pointFor(role);
            verify(graphics->viewport()->rect().contains(graphics->viewport()->mapFromGlobal(position)), scenario + u": target is visible"_s);
            open(scenario, [&] { showHeader(position); }, u"Size Column to Fit"_s);
            for (const auto &column : itemView->visibleRoles()) {
                verify(qAbs(header->columnWidth(column) - (column == role ? preferred : before.value(column))) < 1,
                       scenario + u": only the clicked column is fitted: "_s + QString::fromLatin1(column));
            }
            verify(!header->automaticColumnResizing(), scenario + u": manual widths are retained"_s);
            ViewProperties stored(url);
            QList<int> expected;
            for (const auto &column : itemView->visibleRoles()) {
                expected.append(qCeil(header->columnWidth(column)));
            }
            verify(stored.headerColumnWidths() == expected, scenario + u": widths persist in view properties"_s);
        };
        customWidths();
        open(u"A13"_s, [&] { showHeader(pointFor("size")); });
        const auto blankPosition = graphics->viewport()->mapToGlobal(graphics->mapFromScene(headerWidget->mapToScene(QPointF(-2, headerWidget->size().height() / 2))));
        verify(header->columnRoleAt(blankPosition).isEmpty(), u"A13: a point outside the header has no target column"_s);
        fitOne("size", u"A13-fit-one"_s);
        customWidths();
        container->horizontalScrollBar()->setValue(container->horizontalScrollBar()->maximum() / 2);
        QTest::qWait(100);
        fitOne("size", u"A13-fit-scrolled"_s);
        customWidths();
        open(u"A13-fit-all"_s, [&] { showHeader(pointFor("size")); }, u"Size All Columns to Fit"_s);
        for (const auto &column : itemView->visibleRoles()) {
            verify(qAbs(header->columnWidth(column) - qMax(headerWidget->minimumColumnWidth(), qreal(qCeil(header->preferredColumnWidth(column))))) < 1,
                   u"A13: all columns fit their contents: "_s + QString::fromLatin1(column));
        }
        open(u"A13-date"_s, [&] { showHeader(pointFor("text")); }, u"Date accessed"_s);
        verify(itemView->visibleRoles().contains("accesstime"), u"A13: Date accessed toggles its native column"_s);
        open(u"A13-date-hide"_s, [&] { showHeader(pointFor("text")); }, u"Date accessed"_s);
        open(u"A13-permissions"_s, [&] { showHeader(pointFor("text")); }, u"Permissions"_s);
        verify(itemView->visibleRoles().contains("permissions"), u"A13: Permissions toggles its native column on"_s);
        open(u"A13-permissions-hide"_s, [&] { showHeader(pointFor("text")); }, u"Permissions"_s);
        verify(!itemView->visibleRoles().contains("permissions"), u"A13: Permissions toggles its native column off"_s);
        open(u"A13-path"_s, [&] { showHeader(pointFor("text")); }, u"Path"_s);
        verify(itemView->visibleRoles().contains("path"), u"A13: the root menu toggles the native Path column"_s);
        open(u"A13-path-hide"_s, [&] { showHeader(pointFor("text")); }, u"Path"_s);
        open(u"A13-other"_s, [&] { showHeader(pointFor("text")); }, u"Other"_s, true, {}, true, u"File Extension"_s);
        verify(itemView->visibleRoles().contains("extension"), u"A13: the remaining metadata submenu toggles File Extension"_s);
        open(u"A13-other-hide"_s, [&] { showHeader(pointFor("text")); }, u"Other"_s, true, {}, true, u"File Extension"_s);
        open(u"A13-automatic"_s, [&] { showHeader(pointFor("text")); }, u"Automatic Column Widths"_s);
        verify(header->automaticColumnResizing() && ViewProperties(url).headerColumnWidths().isEmpty(),
               u"A13: automatic mode clears persisted custom widths"_s);
        open(u"A13-custom"_s, [&] { showHeader(pointFor("text")); }, u"Custom Column Widths"_s);
        verify(!header->automaticColumnResizing() && !ViewProperties(url).headerColumnWidths().isEmpty(),
               u"A13: custom mode preserves the current widths"_s);
        open(u"A13-automatic-again"_s, [&] { showHeader(pointFor("text")); }, u"Automatic Column Widths"_s);
        fitOne("size", u"A13-fit-from-auto"_s);
        app.setLayoutDirection(Qt::RightToLeft);
        QTest::qWait(200);
        customWidths();
        container->horizontalScrollBar()->setValue(container->horizontalScrollBar()->maximum() / 2);
        QTest::qWait(100);
        fitOne("size", u"A13-fit-rtl"_s);
        fitOne("type", u"A13-fit-rtl-leading"_s);
        fitOne("text", u"A13-fit-rtl-trailing"_s);
        app.setLayoutDirection(Qt::LeftToRight);
        for (const auto &[scenario, location] : {
                 qMakePair(u"A13-recent-files"_s, QUrl(u"recentlyused:/files"_s)),
                 qMakePair(u"A13-recent-locations"_s, QUrl(u"recentlyused:/locations"_s)),
                 qMakePair(u"A13-trash"_s, QUrl(u"trash:/"_s)),
                 qMakePair(u"A13-search"_s, QUrl(u"filenamesearch:/?search=Alpha&url="_s + url.toString()))}) {
            window.openDirectories({location}, false);
            QTest::qWait(250);
            auto *current = window.activeViewContainer()->view();
            if (current->viewMode() != WinixExplorerView::DetailsView && current->viewMode() != WinixExplorerView::ExplorerDetailsView) {
                current->setViewMode(WinixExplorerView::DetailsView);
            }
            verify(current->visibleRoles().contains("path"), scenario + u": Path is shown automatically"_s);
            if (location.scheme() == u"trash") {
                verify(current->visibleRoles().contains("deletiontime"), scenario + u": deletion time is shown by default"_s);
            }
            auto *currentContainer = current->findChild<KItemListContainer *>();
            auto *currentList = currentContainer->controller()->view();
            if (location.scheme() == u"recentlyused") {
                for (const auto mode : {WinixExplorerView::DetailsView, WinixExplorerView::ExplorerDetailsView}) {
                    for (const auto &widths : QList<QList<int>>{{280, 0, 90}, {280, 120, 90}, {}}) {
                        {
                            ViewProperties props(location);
                            props.setViewMode(mode);
                            props.setVisibleRoles({"text", "path", "size"});
                            props.setHeaderColumnWidths(widths);
                        }
                        current->readSettings();
                        auto *columns = currentList->header();
                        verify(widths.isEmpty() || widths.at(1) == 0
                                   ? columns->columnWidth("path") >= columns->columnWidth("text")
                                   : columns->columnWidth("path") == 120,
                               scenario + u": automatic/new Path is at least Name; explicit width is respected"_s);
                    }
                }
            }
            auto *currentGraphics = qobject_cast<QGraphicsView *>(currentContainer->viewport());
            QPoint globalPoint;
            for (auto *item : currentGraphics->scene()->items()) {
                if (auto *currentHeader = dynamic_cast<KItemListHeaderWidget *>(item)) {
                    const auto scenePoint = currentHeader->mapToScene(QPointF(currentHeader->leftPadding() + 10, currentHeader->size().height() / 2));
                    globalPoint = currentGraphics->viewport()->mapToGlobal(currentGraphics->mapFromScene(scenePoint));
                    break;
                }
            }
            verify(!currentList->header()->columnRoleAt(globalPoint).isEmpty(), scenario + u": menu opens over a real column"_s);
            open(scenario, [&] {
                QMetaObject::invokeMethod(current, "slotHeaderContextMenuRequested", Qt::DirectConnection,
                                          Q_ARG(QPointF, QPointF(globalPoint)));
            });
        }
        qInfo().noquote() << "Failures" << failures.size();
        return failures.isEmpty() ? 0 : 1;
    }
    if (qEnvironmentVariableIsSet("WINIX_A10_ONLY")) {
        select({file});
        const auto timelinePopup = [&] {
            window.activeViewContainer()->view()->requestContextMenu(window.mapToGlobal(QPoint(320, 280)), file, {file},
                                                                     QUrl(u"timeline:/today/"_s));
        };
        open(u"A10"_s, timelinePopup);
        open(u"A10-copy-path"_s, timelinePopup, u"Copy as path"_s);
        checkCopiedPaths({file}, u"A10 original path"_s);
        app.clipboard()->setMimeData(new QMimeData);
        select({folderItem});
        open(u"A10-folder"_s, [&] {
            window.activeViewContainer()->view()->requestContextMenu(window.mapToGlobal(QPoint(320, 280)), folderItem, {folderItem},
                                                                     QUrl(u"timeline:/today/"_s));
        });
        return failures.isEmpty() ? 0 : 1;
    }
    if (qEnvironmentVariableIsSet("WINIX_A9_FOLDER_ONLY") || qEnvironmentVariableIsSet("WINIX_A9_ONLY")) {
        if (qEnvironmentVariableIsSet("WINIX_A9_ONLY")) {
            select({file});
            const auto recent = recentFileItem(file);
            const auto recentPopup = [&] {
                window.activeViewContainer()->view()->requestContextMenu(window.mapToGlobal(QPoint(320, 280)), recent, {recent},
                                                                       QUrl(u"recentlyused:/files"_s));
            };
            open(u"A9"_s, recentPopup);
            open(u"A9-copy-path"_s, recentPopup, u"Copy as path"_s);
            checkCopiedPaths({file}, u"A9 original path"_s);
            app.clipboard()->setMimeData(new QMimeData);
        }
        select({folderItem});
        open(u"A9-folder"_s, [&] {
            window.activeViewContainer()->view()->requestContextMenu(window.mapToGlobal(QPoint(320, 280)), recentFileItem(folderItem), {recentFileItem(folderItem)},
                                                                     QUrl(u"recentlyused:/locations"_s));
        });
        return failures.isEmpty() ? 0 : 1;
    }
    const bool hasFolderSharing = KPluginMetaData::findPluginById(u"kf6/propertiesdialog"_s, u"sambausershareplugin"_s).isValid();
    select({});
    open(u"A1"_s, [&] { popup({}, {}); });
    if (hasFolderSharing) {
        open(u"A1-share"_s, [&] { popup({}, {}); }, u"Give access to"_s);
        auto *dialog = window.findChild<KPropertiesDialog *>();
        verify(dialog && dialog->isVisible() && dialog->url().matches(url, QUrl::StripTrailingSlash) && dialog->currentPage()
                   && plain(dialog->currentPage()->name()) == u"Share"_s,
               u"A1 sharing opens the current folder's Share tab"_s);
        if (dialog) {
            dialog->reject();
        }
    }
    for (const auto &pair : {qMakePair(u"view"_s, u"View"_s), qMakePair(u"sort"_s, u"Sort By"_s),
                             qMakePair(u"group"_s, u"Group By"_s), qMakePair(u"new"_s, u"New"_s)}) {
        open(u"A1-"_s + pair.first, [&] { popup({}, {}); }, pair.second, true, {}, true);
    }
    QTemporaryDir officeDirectory;
    const QUrl officeUrl = QUrl::fromLocalFile(officeDirectory.path());
    window.changeUrl(officeUrl);
    verify(waitFor([&] { return window.activeViewContainer()->url() == officeUrl; }), u"A1 New: opened the creation fixture folder"_s);
    const auto officeDialog = [&](const QString &label) {
        open(u"A1-new-create"_s, [&] { popup({}, {}); }, u"New"_s, true, {}, true, label);
        QInputDialog *dialog = nullptr;
        verify(QTest::qWaitFor([&] {
            dialog = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
            return dialog && dialog->isVisible() && dialog->windowTitle() == label;
        }, 5000), u"A1 New: file name dialog for "_s + label);
        return dialog;
    };
    for (const auto &[label, suffix] : {qMakePair(u"Word Document (.docx)"_s, u".docx"_s),
                                       qMakePair(u"PowerPoint Presentation (.pptx)"_s, u".pptx"_s),
                                       qMakePair(u"Excel Worksheet (.xlsx)"_s, u".xlsx"_s)}) {
        QSignalSpy createdFiles(window.newFileMenu(), &WinixExplorerNewFileMenu::fileCreated);
        if (auto *dialog = officeDialog(label)) {
            const auto name = u"Blank #% fixture"_s + suffix;
            dialog->setTextValue(suffix == u".docx" ? name : u"Blank #% fixture"_s);
            dialog->accept();
            const auto path = QDir(officeDirectory.path()).filePath(name);
            verify(waitFor([&] { return !createdFiles.isEmpty(); }) && createdFiles.size() == 1
                       && createdFiles.front().front().toUrl() == QUrl::fromLocalFile(path),
                   u"A1 New: created "_s + name);
            const auto artifact = artifacts + u"/"_s + theme + suffix;
            if (QFileInfo::exists(artifact)) {
                verify(QFile::remove(artifact), u"A1 New: replace the previous package-validation artifact"_s);
            }
            verify(QFile::copy(path, artifact), u"A1 New: saved created file for package validation"_s);
        }
    }
    if (auto *dialog = officeDialog(u"Word Document (.docx)"_s)) {
        dialog->setTextValue(u"Cancelled"_s);
        dialog->reject();
        verify(!QFileInfo::exists(QDir(officeDirectory.path()).filePath(u"Cancelled.docx"_s)), u"A1 New: cancelling creates no file"_s);
    }
    const auto existingPath = QDir(officeDirectory.path()).filePath(u"Existing.DOCX"_s);
    QFile existing(existingPath);
    fixture(existing);
    if (auto *dialog = officeDialog(u"Word Document (.docx)"_s)) {
        bool sawError = false;
        QTimer dismissError;
        QObject::connect(&dismissError, &QTimer::timeout, &window, [&] {
            if (auto *error = qobject_cast<QDialog *>(QApplication::activeModalWidget()); error && !qobject_cast<QInputDialog *>(error)) {
                sawError = true;
                error->reject();
            }
        });
        dismissError.start(25);
        dialog->setTextValue(u"Existing.DOCX"_s);
        dialog->accept();
        verify(waitFor([&] { return sawError; }), u"A1 New: duplicate name reports an error"_s);
        verify(existing.open(QIODevice::ReadOnly) && existing.readAll() == "context menu fixture\n"
                   && !QFileInfo::exists(existingPath + u".docx"_s),
               u"A1 New: duplicate name preserves existing file and its extension"_s);
        existing.close();
    }
    window.changeUrl(url);
    verify(waitFor([&] { return window.activeViewContainer()->url() == url; }), u"A1 New: returned to the context menu fixture folder"_s);
    select({});
    auto *folderView = window.activeViewContainer()->view();
    const auto originalSortRole = folderView->sortRole();
    for (const auto &[label, role] : {qMakePair(u"Date modified"_s, QByteArray("modificationtime")),
                                     qMakePair(u"Date created"_s, QByteArray("creationtime")),
                                     qMakePair(u"Date accessed"_s, QByteArray("accesstime")),
                                     qMakePair(u"None"_s, QByteArray{})}) {
        open(u"A1-group-activation"_s, [&] { popup({}, {}); }, u"Group By"_s, true, {}, true, label);
        verify(folderView->groupRole() == role && folderView->sortRole() == originalSortRole, u"A1 Group By: activated "_s + label);
    }
    const auto chooseSort = [&](const QString &scenario, const QString &label) {
        open(scenario, [&] { popup({}, {}); }, u"Sort By"_s, true, {}, true, label);
    };
    chooseSort(u"A1-sort-date"_s, u"Date created"_s);
    verify(folderView->sortRole() == "creationtime", u"A1 Sort by: Date created selects the original role"_s);
    chooseSort(u"A1-sort-date-order"_s, u"Newest First"_s);
    verify(folderView->sortOrder() == Qt::DescendingOrder, u"A1 Sort by: Newest First selects descending order"_s);
    chooseSort(u"A1-sort-restore-role"_s, u"Name"_s);
    chooseSort(u"A1-sort-restore-order"_s, u"A-Z"_s);
    const auto chooseLayout = [&](const QString &label) {
        open(u"A1-view-activation"_s, [&] { popup({}, {}); }, u"View"_s, true, {}, true, label);
    };
    for (const auto &[label, size] : {qMakePair(u"Extra large icons"_s, 256), qMakePair(u"Large icons"_s, 96),
                                      qMakePair(u"Medium icons"_s, 48), qMakePair(u"Small icons"_s, 16)}) {
        chooseLayout(label);
        verify(folderView->viewMode() == WinixExplorerView::IconsView
                   && folderView->zoomLevel() == ZoomLevelInfo::zoomLevelForIconSize(QSize(size, size)),
               u"A1 View: activated "_s + label);
    }
    chooseLayout(u"Small icons"_s);
    verify(window.actionCollection()->action(u"ribbon_icon_size_16"_s)->isChecked(), u"A1 View: reselecting the active icon size keeps it checked"_s);
    for (const auto &[label, mode] : {qMakePair(u"List"_s, WinixExplorerView::CompactView),
                                      qMakePair(u"Details"_s, WinixExplorerView::ExplorerDetailsView),
                                      qMakePair(u"Tiles"_s, WinixExplorerView::TilesView),
                                      qMakePair(u"Content"_s, WinixExplorerView::ContentView),
                                      qMakePair(u"Details Tree"_s, WinixExplorerView::DetailsView)}) {
        chooseLayout(label);
        verify(folderView->viewMode() == mode, u"A1 View: activated "_s + label);
    }
    select({file});
    open(u"A2"_s, [&] { popup(file, {file}); });

    const auto clipboardText = u"Create shortcut clipboard fixture"_s;
    app.clipboard()->setText(clipboardText);
    for (const auto &name : {u"Alpha.txt - Shortcut.desktop"_s, u"Alpha.txt - Shortcut (2).desktop"_s}) {
        open(u"A2-shortcut"_s, [&] { popup(file, {file}); }, u"Create shortcut"_s);
        const auto path = QDir(root).filePath(name);
        const KDesktopFile shortcut(path);
        verify(QFileInfo::exists(path) && shortcut.hasLinkType() && QUrl(shortcut.readUrl()) == file.url(),
               u"A2: created a uniquely named .desktop link to the selected file"_s);
    }
    verify(app.clipboard()->text() == clipboardText, u"A2: creating shortcuts preserves the clipboard"_s);
    app.clipboard()->setMimeData(new QMimeData);
    if (QFile::setPermissions(root, QFileDevice::ReadOwner | QFileDevice::ExeOwner) && !QFileInfo(root).isWritable()) {
        open(u"A2-read-only"_s, [&] { popup(file, {file}); });
        open(u"A8-read-only"_s, [&] {
            window.activeViewContainer()->view()->requestContextMenu(window.mapToGlobal(QPoint(320, 280)), file, {file},
                                                                   QUrl(u"filenamesearch:/?search=Alpha"_s));
        });
        open(u"A10-read-only"_s, [&] {
            window.activeViewContainer()->view()->requestContextMenu(window.mapToGlobal(QPoint(320, 280)), file, {file},
                                                                   QUrl(u"timeline:/today/"_s));
        });
        const auto recent = recentFileItem(file);
        open(u"A9-read-only"_s, [&] {
            window.activeViewContainer()->view()->requestContextMenu(window.mapToGlobal(QPoint(320, 280)), recent, {recent},
                                                                   QUrl(u"recentlyused:/files"_s));
        });
        select({folderItem});
        open(u"A3-read-only"_s, [&] { popup(folderItem, {folderItem}); });
        select({file, otherFile});
        open(u"A5-read-only"_s, [&] { popup(file, {file, otherFile}); });
        select({folderItem, destinationItem});
        open(u"A6-read-only"_s, [&] { popup(folderItem, {folderItem, destinationItem}); });
        select({file, folderItem});
        open(u"A7-read-only"_s, [&] { popup(file, {file, folderItem}); });
    }
    verify(QFile::setPermissions(root, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner),
           u"A2: restored fixture folder permissions"_s);

    select({folderItem});
    open(u"A3"_s, [&] { popup(folderItem, {folderItem}); });
    if (hasFolderSharing) {
        open(u"A3-share"_s, [&] { popup(folderItem, {folderItem}); }, u"Give access to"_s);
        auto *dialog = window.findChild<KPropertiesDialog *>();
        verify(dialog && dialog->isVisible() && dialog->url().matches(folder, QUrl::StripTrailingSlash) && dialog->currentPage()
                   && plain(dialog->currentPage()->name()) == u"Share"_s,
               u"A3 sharing opens the selected folder's Share tab"_s);
        if (dialog) {
            dialog->reject();
        }
    }
    app.clipboard()->setText(clipboardText);
    for (const auto &name : {u"Folder - Shortcut.desktop"_s, u"Folder - Shortcut (2).desktop"_s}) {
        open(u"A3-shortcut"_s, [&] { popup(folderItem, {folderItem}); }, u"Create shortcut"_s);
        const auto path = QDir(root).filePath(name);
        const KDesktopFile shortcut(path);
        verify(QFileInfo::exists(path) && shortcut.hasLinkType() && QUrl(shortcut.readUrl()) == folder,
               u"A3: created a uniquely named .desktop link to the selected folder"_s);
    }
    verify(app.clipboard()->text() == clipboardText, u"A3: creating shortcuts preserves the clipboard"_s);

    const auto folderPath = folder.toLocalFile();
    const auto folderPermissions = QFile::permissions(folderPath);
    verify(QFile::setPermissions(folderPath, QFileDevice::ReadOwner | QFileDevice::ExeOwner), u"A3: made the paste destination read-only"_s);
    if (!QFileInfo(folderPath).isWritable()) {
        const KFileItem readOnlyFolder(folder);
        open(u"A3-paste-read-only"_s, [&] { popup(readOnlyFolder, {readOnlyFolder}); });
    }
    verify(QFile::setPermissions(folderPath, folderPermissions), u"A3: restored paste destination permissions"_s);

    const auto textFileName = u"Clipboard Text.txt"_s;
    QTimer enterPasteName;
    QObject::connect(&enterPasteName, &QTimer::timeout, &window, [&] {
        if (auto *dialog = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
            dialog && dialog->labelText().contains(u"Filename for clipboard content")) {
            enterPasteName.stop();
            dialog->setTextValue(textFileName);
            dialog->accept();
        }
    });
    enterPasteName.start(25);
    open(u"A3-paste-text"_s, [&] { popup(folderItem, {folderItem}); }, u"Paste"_s);
    verify(waitFor([&] {
        QFile pasted(QDir(folderPath).filePath(textFileName));
        return pasted.open(QIODevice::ReadOnly) && pasted.readAll() == clipboardText.toUtf8();
    }), u"A3: pasted clipboard text into a file inside the selected folder"_s);
    enterPasteName.stop();
    app.clipboard()->setMimeData(new QMimeData);
    select({file, otherFile});
    open(u"A5"_s, [&] { popup(file, {file, otherFile}); }, u"Copy as path"_s);
    checkCopiedPaths({file, otherFile}, u"A5"_s);
    if (!KApplicationTrader::queryByMimeType(file.mimetype(), [&](const KService::Ptr &service) {
            return service->desktopEntryName() != app.desktopFileName();
        }).isEmpty()) {
        open(u"A5-open-with"_s, [&] { popup(file, {file, otherFile}); }, u"Open with"_s, true, {}, true);
    }
    app.clipboard()->setText(clipboardText);
    select({file, imageFile});
    open(u"A5-mixed-types"_s, [&] { popup(file, {file, imageFile}); });
    select({imageFile, secondImageFile});
    open(u"A5-images"_s, [&] { popup(imageFile, {imageFile, secondImageFile}); });
    select({file, otherFile});
    open(u"A5-with-clipboard"_s, [&] { popup(file, {file, otherFile}); }, u"Create shortcut"_s);
    for (const auto &[name, target] : {qMakePair(u"Alpha.txt - Shortcut (3).desktop"_s, file.url()),
                                      qMakePair(u"Beta.txt - Shortcut.desktop"_s, otherFile.url())}) {
        const auto path = QDir(root).filePath(name);
        const KDesktopFile shortcut(path);
        verify(QFileInfo::exists(path) && shortcut.hasLinkType() && QUrl(shortcut.readUrl()) == target,
               u"A5: created a uniquely named .desktop link to "_s + target.fileName());
    }
    verify(app.clipboard()->text() == clipboardText, u"A5: creating shortcuts preserves the clipboard"_s);
    app.clipboard()->setMimeData(new QMimeData);
    select({folderItem, destinationItem});
    open(u"A6"_s, [&] { popup(folderItem, {folderItem, destinationItem}); }, u"Copy as path"_s);
    checkCopiedPaths({folderItem, destinationItem}, u"A6"_s);
    app.clipboard()->setText(clipboardText);
    QStringList slideshowFixtures;
    if (KPluginMetaData::findPluginById(u"kf6/kfileitemaction"_s, u"slideshowfileitemaction"_s).isValid()) {
        QImage image(8, 8, QImage::Format_RGB32);
        image.fill(Qt::blue);
        for (const auto &directory : {folder, destination}) {
            const auto imagePath = QDir(directory.toLocalFile()).filePath(u"Slideshow fixture.png"_s);
            verify(image.save(imagePath), u"created a slideshow image"_s);
            slideshowFixtures.append(imagePath);
        }
        select({folderItem});
        open(u"A3-slideshow"_s, [&] { popup(folderItem, {folderItem}); });
        select({folderItem, destinationItem});
    }
    open(u"A6-with-clipboard"_s, [&] { popup(folderItem, {folderItem, destinationItem}); }, u"Create shortcut"_s);
    for (const auto &imagePath : slideshowFixtures) {
        verify(QFile::remove(imagePath), u"removed a slideshow fixture"_s);
    }
    for (const auto &[name, target] : {qMakePair(u"Folder - Shortcut (3).desktop"_s, folder),
                                      qMakePair(u"Destination - Shortcut.desktop"_s, destination)}) {
        const auto path = QDir(root).filePath(name);
        const KDesktopFile shortcut(path);
        verify(QFileInfo::exists(path) && shortcut.hasLinkType() && QUrl(shortcut.readUrl()) == target,
               u"A6: created a uniquely named .desktop link to "_s + target.fileName());
    }
    verify(app.clipboard()->text() == clipboardText, u"A6: creating shortcuts preserves the clipboard"_s);
    app.clipboard()->setMimeData(new QMimeData);
    select({file, folderItem});
    open(u"A7"_s, [&] { popup(file, {file, folderItem}); }, u"Copy as path"_s);
    checkCopiedPaths({file, folderItem}, u"A7"_s);
    if (auto *button = window.findChild<QToolButton *>(u"copy_location"_s)) {
        app.clipboard()->setText(clipboardText);
        button->click();
        checkCopiedPaths({file, folderItem}, u"Ribbon Copy path"_s);
    }
    app.clipboard()->setText(clipboardText);
    const auto showCopyMoveMenu = ContextMenuSettings::showCopyMoveMenu();
    ContextMenuSettings::setShowCopyMoveMenu(true);
    select({file, otherFile});
    open(u"A5-copy-move-to"_s, [&] { popup(file, {file, otherFile}); }, u"Copy To"_s, true, {}, true);
    select({file, folderItem});
    open(u"A7-with-clipboard"_s, [&] { popup(folderItem, {file, folderItem}); }, u"Create shortcut"_s);
    ContextMenuSettings::setShowCopyMoveMenu(showCopyMoveMenu);
    for (const auto &item : {file, folderItem}) {
        const auto path = QDir(root).filePath(item.name() + u" - Shortcut (4).desktop"_s);
        const KDesktopFile shortcut(path);
        verify(QFileInfo::exists(path) && shortcut.hasLinkType() && QUrl(shortcut.readUrl()) == item.url(),
               u"A7: created a uniquely named .desktop link to "_s + item.name());
    }
    verify(app.clipboard()->text() == clipboardText, u"A7: creating shortcuts preserves the clipboard"_s);
    app.clipboard()->setMimeData(new QMimeData);
    select({folderItem});
    open(u"A3-rtl"_s, [&] { popup(folderItem, {folderItem}); }, {}, true, Qt::RightToLeft);

    select({file});
    open(u"A2-copy"_s, [&] { popup(file, {file}); }, u"Copy"_s);
    verify(waitFor([&] { return app.clipboard()->mimeData() && app.clipboard()->mimeData()->urls().contains(file.url()); }), u"copy fixture URL"_s);
    open(u"A2-copy-path"_s, [&] { popup(file, {file}); }, u"Copy as path"_s);
    verify(app.clipboard()->text() == first.fileName(), u"Copy as path preserves exact clipboard path"_s);
    open(u"A2-copy-again"_s, [&] { popup(file, {file}); }, u"Copy"_s);
    select({folderItem});
    open(u"A3-paste-file"_s, [&] { popup(folderItem, {folderItem}); }, u"Paste"_s);
    verify(waitFor([&] {
        QFile pasted(QDir(folderPath).filePath(file.name()));
        return pasted.open(QIODevice::ReadOnly) && pasted.readAll() == "context menu fixture\n";
    }), u"A3: pasted the copied file inside the selected folder"_s);
    select({destinationItem});
    open(u"A3-open"_s, [&] { popup(destinationItem, {destinationItem}); }, u"Open"_s);
    verify(waitFor([&] { return window.activeViewContainer()->url().matches(destination, QUrl::StripTrailingSlash); }),
           u"Open did not navigate to the selected destination. Actual URL "_s + window.activeViewContainer()->url().toDisplayString());
    open(u"A1-paste"_s, [&] { popup({}, {}); }, u"Paste"_s);
    verify(waitFor([&] { return QFileInfo::exists(destination.toLocalFile() + u"/Alpha.txt"_s); }), u"pasted file exists on disk"_s);

    window.changeUrl(url);
    verify(waitFor([&] { return window.activeViewContainer()->url().matches(url, QUrl::StripTrailingSlash); }), u"return to fixture root"_s);
    auto *view = window.activeViewContainer()->view();
    select({file});
    const auto special = [&](const QUrl &location) {
        view->requestContextMenu(window.mapToGlobal(QPoint(320, 280)), file, {file}, location);
    };
    open(u"A8"_s, [&] { special(QUrl(u"filenamesearch:/?search=Alpha"_s)); });
    app.clipboard()->setMimeData(new QMimeData);
    select({folderItem});
    open(u"A8-folder"_s, [&] {
        view->requestContextMenu(window.mapToGlobal(QPoint(320, 280)), folderItem, {folderItem}, QUrl(u"filenamesearch:/?search=Folder"_s));
    }, u"Open folder location"_s, true, {}, true);
    select({file});
    ContextMenuSettings::setShowCopyMoveMenu(true);
    open(u"A8-destinations"_s, [&] { special(QUrl(u"filenamesearch:/?search=Alpha"_s)); });
    ContextMenuSettings::setShowCopyMoveMenu(false);

    QUrl searchUrl(u"filenamesearch:/"_s);
    QUrlQuery searchQuery;
    searchQuery.addQueryItem(u"search"_s, u"Alpha"_s);
    searchQuery.addQueryItem(u"url"_s, url.toString());
    searchUrl.setQuery(searchQuery);
    window.changeUrl(searchUrl);
    select({file});
    open(u"A8-live-copy-path"_s, [&] { popup(file, {file}); }, u"Copy as path"_s);
    checkCopiedPaths({file}, u"A8 actual search result"_s);
    const auto priorContainers = window.findChildren<WinixExplorerViewContainer *>();
    open(u"A8-live-parent-tab"_s, [&] { popup(file, {file}); }, u"Open file location in new tab"_s);
    verify(waitFor([&] {
        for (auto *container : window.findChildren<WinixExplorerViewContainer *>()) {
            if (!priorContainers.contains(container) && container->url().matches(url, QUrl::StripTrailingSlash)
                && container->view()->selectedItems().urlList().contains(file.url())) {
                return true;
            }
        }
        return false;
    }), u"A8: parent-tab command opens the parent and selects the result"_s);
    // The new-tab action can change the active view. Exercise the next command
    // from a fresh search instead of reusing the previous tab's popup state.
    window.changeUrl(searchUrl);
    select({file});
    open(u"A8-live-parent"_s, [&] { popup(file, {file}); }, u"Open file location"_s);
    verify(waitFor([&] {
        return window.activeViewContainer()->url().matches(url, QUrl::StripTrailingSlash)
            && window.activeViewContainer()->view()->selectedItems().urlList().contains(file.url());
    }), u"A8: location command opens the parent and selects the result"_s);
    searchQuery.removeAllQueryItems(u"search"_s);
    searchQuery.addQueryItem(u"search"_s, u"Folder"_s);
    searchUrl.setQuery(searchQuery);
    window.changeUrl(searchUrl);
    select({folderItem});
    const auto priorFolderContainers = window.findChildren<WinixExplorerViewContainer *>();
    open(u"A8-folder-live-parent-tab"_s, [&] { popup(folderItem, {folderItem}); },
         u"Open folder location"_s, true, {}, true, u"Open in new tab"_s);
    verify(waitFor([&] {
        for (auto *container : window.findChildren<WinixExplorerViewContainer *>()) {
            if (!priorFolderContainers.contains(container) && container->url().matches(url, QUrl::StripTrailingSlash)
                && container->view()->selectedItems().urlList().contains(folderItem.url())) {
                return true;
            }
        }
        return false;
    }), u"A8 folder submenu: parent-tab command opens the parent and selects the folder result"_s);
    open(u"A8-folder-live-parent"_s, [&] { popup(folderItem, {folderItem}); },
         u"Open folder location"_s, true, {}, true, u"Open"_s);
    verify(waitFor([&] {
        return window.activeViewContainer()->url().matches(url, QUrl::StripTrailingSlash)
            && window.activeViewContainer()->view()->selectedItems().urlList().contains(folderItem.url());
    }), u"A8 folder submenu: Open navigates to the parent and selects the folder result"_s);
    window.changeUrl(url);
    verify(waitFor([&] { return window.activeViewContainer()->url().matches(url, QUrl::StripTrailingSlash); }),
           u"returned to the fixture root after search navigation"_s);
    view = window.activeViewContainer()->view();
    select({file});
    const auto recent = recentFileItem(file);
    const auto recentPopup = [&] {
        window.activeViewContainer()->view()->requestContextMenu(window.mapToGlobal(QPoint(320, 280)), recent, {recent},
                                                               QUrl(u"recentlyused:/files"_s));
    };
    open(u"A9"_s, recentPopup);
    open(u"A9-copy-path"_s, recentPopup, u"Copy as path"_s);
    checkCopiedPaths({file}, u"A9 original path"_s);
    select({folderItem});
    open(u"A9-folder"_s, [&] {
        window.activeViewContainer()->view()->requestContextMenu(window.mapToGlobal(QPoint(320, 280)), recentFileItem(folderItem), {recentFileItem(folderItem)},
                                                               QUrl(u"recentlyused:/locations"_s));
    });
    select({file});
    open(u"A10"_s, [&] { special(QUrl(u"timeline:/today"_s)); });
    open(u"A10-copy-path"_s, [&] { special(QUrl(u"timeline:/today"_s)); }, u"Copy as path"_s);
    checkCopiedPaths({file}, u"A10 original path"_s);
    select({folderItem});
    open(u"A10-folder"_s, [&] {
        view->requestContextMenu(window.mapToGlobal(QPoint(320, 280)), folderItem, {folderItem}, QUrl(u"timeline:/today"_s));
    });
    select({file, otherFile});
    open(u"A5-search"_s, [&] {
        view->requestContextMenu(window.mapToGlobal(QPoint(320, 280)), file, {file, otherFile}, QUrl(u"filenamesearch:/?search=txt"_s));
    }, u"Copy as path"_s);
    checkCopiedPaths({file, otherFile}, u"multiple search results"_s);
    for (const auto &[name, target] : {qMakePair(u"A4"_s, first.fileName()), qMakePair(u"A4-folder"_s, folder.toLocalFile()),
                                     qMakePair(u"A4-dangling"_s, QString(root + u"/MissingTarget"_s))}) {
        const auto path = root + u"/"_s + name + u"-link"_s;
        verify(QFile::link(target, path), name + u": created symbolic link"_s);
        const KFileItem link(QUrl::fromLocalFile(path));
        select({link});
        open(name, [&] { popup(link, {link}); });
    }
    if (QFile::setPermissions(root, QFileDevice::ReadOwner | QFileDevice::ExeOwner) && !QFileInfo(root).isWritable()) {
        const KFileItem link(QUrl::fromLocalFile(root + u"/A4-link"_s));
        select({link});
        open(u"A4-read-only"_s, [&] { popup(link, {link}); });
    }
    verify(QFile::setPermissions(root, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner),
           u"A4: restored fixture folder permissions"_s);
    view->reload();
    verify(waitFor([&] { return view->isFolderWritable(); }), u"A4: fixture view is writable again"_s);

    view->setViewMode(WinixExplorerView::DetailsView);
    QTest::qWait(200);
    select({file});
    const auto renamedPath = root + u"/RenamedAlpha.txt"_s;
    open(u"A2-rename"_s, [&] { popup(file, {file}); }, u"Rename"_s);
    verify(waitFor([&] {
        for (auto *edit : window.findChildren<QTextEdit *>()) {
            if (edit->isVisible() && edit->inherits("KItemListRoleEditor")) return true;
        }
        return false;
    }), u"A14: inline name editor is visible"_s);
    for (auto *edit : window.findChildren<QTextEdit *>()) {
        if (edit->isVisible() && edit->inherits("KItemListRoleEditor")) {
            open(u"A14"_s, [&] { context(*edit->viewport()); });
            edit->setPlainText(u"RenamedAlpha.txt"_s);
            QTest::keyClick(edit, Qt::Key_Return);
            break;
        }
    }
    verify(waitFor([&] { return QFileInfo::exists(renamedPath); }), u"Rename updated the file on disk"_s);
    open(u"A1-undo"_s, [&] { popup({}, {}); }, u"Undo"_s);
    verify(waitFor([&] { return QFileInfo::exists(first.fileName()) && !QFileInfo::exists(renamedPath); }),
           u"Undo restored the original filename"_s);

    open(u"A13"_s, [&] {
        QMetaObject::invokeMethod(view, "slotHeaderContextMenuRequested", Qt::DirectConnection,
                                  Q_ARG(QPointF, QPointF(window.mapToGlobal(QPoint(370, 205)))));
    }, u"Size All Columns to Fit"_s);

    auto *location = window.activeViewContainer()->urlNavigator();
    if (auto *fileNavigator = location->fileNavigator()) {
        open(u"D2"_s, [&] { context(*fileNavigator); });
    }
    if (auto *replace = window.actionCollection()->action(u"replace_location"_s)) {
        replace->trigger();
        QTest::qWait(150);
        if (auto *edit = location->lineEdit()) {
            open(u"D3"_s, [&] { context(*edit); });
        }
    }
    window.activeViewContainer()->setFilterBarVisible(true);
    QTest::qWait(200);
    for (auto *edit : window.findChildren<QLineEdit *>()) {
        if (edit->isVisible() && edit->placeholderText().contains(u"Filter"_s)) {
            open(u"D6"_s, [&] { context(*edit); });
            break;
        }
    }
    window.activeViewContainer()->setFilterBarVisible(false);

    if (auto *search = window.actionCollection()->action(u"toggle_search"_s)) {
        search->trigger();
        QTest::qWait(200);
        for (auto *edit : window.findChildren<QLineEdit *>()) {
            if (edit->isVisible() && edit->placeholderText().contains(u"Search"_s)) {
                const auto id = edit->objectName() == u"ribbonSearchBox" ? u"D5"_s : u"D4"_s;
                open(id, [&] { context(*edit); });
                break;
            }
        }
        window.changeUrl(url);
    }

    window.openNewTab(destination);
    for (auto *tabBar : window.findChildren<QTabBar *>()) {
        if (tabBar->isVisible() && tabBar->inherits("WinixExplorerTabBar")) {
            QTest::qWait(200);
            open(u"D1"_s, [&] { context(*tabBar, tabBar->tabRect(0).center()); });
            break;
        }
    }
    for (const auto &entry : {qMakePair(u"D9"_s, u"ribbonTabsRow"_s), qMakePair(u"D10"_s, u"ribbonCommandRow"_s)}) {
        if (auto *row = window.findChild<QToolBar *>(entry.second); row && row->isVisible()) {
            open(entry.first, [&] { context(*row, QPoint(5, 5)); });
        }
    }
    if (auto *ribbonRow = window.findChild<QToolBar *>(u"ribbonTabsRow"_s); ribbonRow && ribbonRow->isVisible()) {
        auto *commandRow = window.findChild<QToolBar *>(u"ribbonCommandRow"_s);
        if (commandRow && commandRow->isVisible()) {
            open(u"D9-collapse"_s, [&] { context(*ribbonRow, QPoint(5, 5)); }, u"Collapse Ribbon"_s);
            verify(!commandRow->isVisible(), u"Ribbon context action collapsed the live command row"_s);
            open(u"D9-expand"_s, [&] { context(*ribbonRow, QPoint(5, 5)); }, u"Collapse Ribbon"_s);
            verify(commandRow->isVisible(), u"Ribbon context action expanded the live command row"_s);
        }
    }
    window.changeUrl(url);

    if (auto *places = window.findChild<PlacesPanel *>()) {
        open(u"C1"_s, [&] { context(*places->viewport(), QPoint(15, places->viewport()->height() - 8)); });
        open(u"C2"_s, [&] { context(*places->viewport(), QPoint(15, 5)); });
        for (int idx = 0; idx < places->model()->rowCount(); ++idx) {
            const auto index = places->model()->index(idx, 0);
            const auto placeUrl = index.data(KFilePlacesModel::UrlRole).toUrl();
            const auto group = index.data(KFilePlacesModel::GroupRole).toString();
            const bool device = group == u"Devices" || group == u"Removable Devices";
            if (device || placeUrl == QUrl::fromLocalFile(QDir::homePath()) || placeUrl == ThisPc::url() || placeUrl.scheme() == u"trash") {
                places->scrollTo(index);
                places->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);
                const auto rect = places->visualRect(index);
                if (places->viewport()->rect().contains(rect.center())) {
                    const auto id = device ? u"C5"_s
                        : placeUrl == ThisPc::url() ? u"B12"_s : placeUrl.scheme() == u"trash" ? u"C4"_s : u"C3"_s;
                    open(id, [&] { context(*places->viewport(), rect.center()); });
                }
            }
        }
    }

    for (const auto &entry : {QString(u"foldersDock"_s), QString(u"infoDock"_s)}) {
        if (auto *dock = window.findChild<QDockWidget *>(entry)) {
            dock->show();
            QTest::qWait(150);
            if (entry == u"infoDock") {
                if (auto *panel = dock->widget()) {
                    open(u"C8"_s, [&] { context(*panel); });
                    for (auto *label : panel->findChildren<QLabel *>()) {
                        if (label->isVisible() && label->textInteractionFlags() && !label->text().isEmpty()) {
                            open(u"C9"_s, [&] { context(*label); });
                            break;
                        }
                    }
                }
            }
            if (entry == u"foldersDock") {
                open(u"D8"_s, [&] { context(*dock, QPoint(8, 8)); });
                if (auto *panel = dock->findChild<FoldersPanel *>()) {
                    if (auto *tree = panel->findChild<KItemListContainer *>()) {
                        auto *controller = tree->controller();
                        const auto pos = panel->mapToGlobal(QPoint(30, 80));
                        open(u"C7"_s, [&] { Q_EMIT controller->viewContextMenuRequested(pos); });
                        if (controller->model() && controller->model()->count() > 0) {
                            open(u"C6"_s, [&] { Q_EMIT controller->itemContextMenuRequested(0, pos); });
                        }
                    }
                }
            }
        }
    }

    for (auto *toolbar : window.findChildren<QToolBar *>()) {
        if (toolbar->isVisible() && toolbar->inherits("KToolBar")) {
            open(u"D7"_s, [&] { context(*toolbar, QPoint(5, 5)); });
            break;
        }
    }

    for (auto *status : window.findChildren<WinixExplorerStatusBar *>()) {
        if (status->isVisible()) {
            open(u"D11"_s, [&] { context(*status, QPoint(8, status->height() / 2)); }, u"Show Zoom Slider"_s);
            break;
        }
    }

    QMimeData dropSource;
    dropSource.setUrls({otherFile.url()});
    open(u"F1"_s, [&] {
        QDropEvent event(QPointF(20, 20), Qt::CopyAction | Qt::MoveAction | Qt::LinkAction,
                         &dropSource, Qt::RightButton, Qt::NoModifier);
        DragAndDropHelper::dropUrls(destination, &event, &window);
        QTest::qWait(350);
    }, u"Copy Here"_s);
    verify(waitFor([&] { return QFileInfo::exists(destination.toLocalFile() + u"/Beta.txt"_s); }), u"drop Copy Here copied the source"_s);

    checkRemovalMenus(window, root, popup, select, checkCopiedPaths);

    QDialog dialog(&window);
    QLineEdit editor(u"Selection fixture"_s, &dialog);
    dialog.resize(340, 80);
    editor.resize(300, 30);
    dialog.show();
    editor.setFocus();
    QTest::qWait(180);
    open(u"E1"_s, [&] { context(editor); }, u"Select All"_s);
    verify(editor.selectedText() == editor.text(), u"Qt editable menu Select All selected the original text"_s);
    editor.deselect();
    QTest::keyClick(&editor, Qt::Key_A, Qt::ControlModifier);
    verify(editor.selectedText() == editor.text(), u"Ctrl+A still selects the text after closing the menu"_s);
    editor.setEchoMode(QLineEdit::Password);
    open(u"E2"_s, [&] { context(editor); });
    QSpinBox spin(&dialog);
    spin.setRange(0, 10);
    spin.setValue(3);
    spin.move(0, 36);
    spin.show();
    open(u"E3"_s, [&] { context(spin); }, u"Step up"_s);
    verify(spin.value() == 4, u"Qt spin box Step up updated its value"_s);
    QScrollBar vertical(Qt::Vertical, &dialog);
    vertical.setRange(0, 100);
    vertical.show();
    open(u"D12"_s, [&] { context(vertical); }, u"Bottom"_s);
    verify(vertical.value() == 100, u"vertical scrollbar jumped to the end"_s);
    QScrollBar horizontal(Qt::Horizontal, &dialog);
    horizontal.setRange(0, 100);
    horizontal.show();
    open(u"D13"_s, [&] { context(horizontal); });
    QComboBox combo(&dialog);
    combo.setEditable(true);
    combo.addItem(u"Combo fixture"_s);
    combo.show();
    open(u"E4"_s, [&] { context(*combo.lineEdit()); });
    QLabel label(u"Selectable fixture"_s, &dialog);
    label.setTextInteractionFlags(Qt::TextSelectableByMouse);
    label.show();
    open(u"E5"_s, [&] { context(label); });
    dialog.close();

    QFileDialog picker(&window);
    picker.setOption(QFileDialog::DontUseNativeDialog);
    picker.setDirectory(root);
    picker.setFileMode(QFileDialog::ExistingFile);
    picker.show();
    QTest::qWait(200);
    for (auto *fileView : picker.findChildren<QAbstractItemView *>()) {
        if (fileView->isVisible() && (fileView->objectName() == u"listView" || fileView->objectName() == u"treeView")) {
            open(u"E6"_s, [&] { context(*fileView->viewport(), QPoint(40, 30)); });
            break;
        }
    }
    picker.close();

    QDialog kdeDialog(&window);
    auto *dialogLayout = new QVBoxLayout(&kdeDialog);
    auto *filePicker = new KFileWidget(QUrl::fromLocalFile(root), &kdeDialog);
    dialogLayout->addWidget(filePicker);
    kdeDialog.resize(750, 570);
    kdeDialog.show();
    QTest::qWait(300);
    if (auto *navigator = filePicker->findChild<KUrlNavigator *>()) {
        open(u"E7"_s, [&] { context(*navigator); });
    }
    for (auto *locationList : filePicker->findChildren<QAbstractItemView *>()) {
        if (locationList->isVisible() && locationList->inherits("KFilePlacesView")) {
            open(u"E8"_s, [&] { context(*locationList->viewport(), QPoint(15, 5)); });
            break;
        }
    }
    kdeDialog.close();

    QPlainTextEdit preview(u"Preview fixture"_s, &window);
    preview.setObjectName(u"previewText"_s);
    preview.setReadOnly(true);
    preview.setGeometry(20, 200, 280, 100);
    preview.show();
    open(u"C10"_s, [&] { context(*preview.viewport()); }, u"Select All"_s);
    verify(preview.textCursor().hasSelection(), u"Qt preview Select All selected the original read-only text"_s);
    preview.hide();

    QDockWidget terminal(&window);
    terminal.setObjectName(u"terminalDock"_s);
    auto *terminalText = new QLineEdit(u"terminal exclusion fixture"_s, &terminal);
    terminal.setWidget(terminalText);
    window.addDockWidget(Qt::LeftDockWidgetArea, &terminal);
    terminal.show();
    open(u"C11-excluded"_s, [&] { context(*terminalText); }, {}, false);
    terminal.hide();

    QMenu ordinary(&window);
    ordinary.addAction(u"Toolbar entry"_s);
    open(u"non-context-control"_s, [&] { ordinary.exec(window.mapToGlobal(QPoint(320, 280))); }, {}, false);

    if (ThisPc::plugin()) {
        window.changeUrl(ThisPc::url());
        auto *dashboard = window.activeViewContainer()->findChild<QWidget *>(u"thisPcView"_s);
        verify(dashboard != nullptr, u"This PC dashboard page loaded"_s);
        if (dashboard) {
            QTest::qWait(300);
            open(u"B1"_s, [&] { context(*dashboard); });
            open(u"B1-refresh"_s, [&] { context(*dashboard); }, u"Refresh"_s);
            for (auto *itemView : dashboard->findChildren<QAbstractItemView *>()) {
                if (!itemView->isVisible() || !itemView->model()) {
                    continue;
                }
                const auto rootIndex = itemView->rootIndex();
                for (int row = 0; row < itemView->model()->rowCount(rootIndex); ++row) {
                    const auto index = itemView->model()->index(row, 0, rootIndex);
                    const auto name = index.data().toString();
                    const auto rect = itemView->visualRect(index);
                    if (!rect.isValid() || !itemView->viewport()->rect().contains(rect.center())) {
                        continue;
                    }
                    if (name == u"Added folder fixture") {
                        open(u"B4"_s, [&] { context(*itemView->viewport(), rect.center()); });
                    }
                    if (name.compare(u"Documents"_s, Qt::CaseInsensitive) == 0) {
                        open(u"B3"_s, [&] { context(*itemView->viewport(), rect.center()); });
                    }
                    if (name.contains(u"System", Qt::CaseInsensitive) || name.contains(u"(C:)")) {
                        open(u"B5"_s, [&] { context(*itemView->viewport(), rect.center()); });
                        break;
                    }
                }
            }
            window.activeViewContainer()->view()->setViewMode(WinixExplorerView::DetailsView);
            QTest::qWait(180);
            for (auto *itemView : dashboard->findChildren<QAbstractItemView *>()) {
                if (itemView->isVisible() && itemView->model() && !itemView->rootIndex().isValid()
                    && itemView->model()->rowCount() > 0) {
                    const auto header = itemView->visualRect(itemView->model()->index(0, 0));
                    if (header.isValid() && itemView->viewport()->rect().contains(header.center())) {
                        open(u"B2"_s, [&] { context(*itemView->viewport(), header.center()); });
                    }
                    if (auto *tree = qobject_cast<QTreeView *>(itemView)) {
                        auto *model = qobject_cast<QStandardItemModel *>(tree->model());
                        const auto simulate = [&](const QString &id, ThisPc::Section section, ThisPc::EntryKind kind) {
                            auto *parent = model->item(section);
                            auto *adaptor = new QStandardItem(u"Temporary "_s + id);
                            adaptor->setData(static_cast<int>(kind), ThisPc::KindRole);
                            adaptor->setData(id == u"B9" ? u"4b3711b7-6c32-46cc-b45b-43c478c3468b"_s : QString(u"fixture-"_s + id), ThisPc::IdRole);
                            adaptor->setData(QUrl::fromLocalFile(root), ThisPc::UrlRole);
                            parent->appendRow(adaptor);
                            const auto index = QPersistentModelIndex(adaptor->index());
                            tree->expand(parent->index());
                            tree->scrollTo(index);
                            QTest::qWait(50);
                            const auto position = tree->visualRect(index).center();
                            if (index.isValid() && tree->viewport()->rect().contains(position)) {
                                open(id + u"-fixture"_s, [&] { context(*tree->viewport(), position); });
                            }
                            if (index.isValid()) {
                                model->removeRow(index.row(), index.parent());
                            }
                        };
                        simulate(u"B6"_s, ThisPc::Drives, ThisPc::EntryKind::Device);
                        simulate(u"B7"_s, ThisPc::Removable, ThisPc::EntryKind::Device);
                        simulate(u"B8"_s, ThisPc::Removable, ThisPc::EntryKind::UnknownPartition);
                        simulate(u"B9"_s, ThisPc::Drives, ThisPc::EntryKind::RegisteredVolume);
                        simulate(u"B10"_s, ThisPc::Network, ThisPc::EntryKind::NetworkShortcut);
                        simulate(u"B11"_s, ThisPc::Network, ThisPc::EntryKind::NetworkDrive);
                    }
                    break;
                }
            }
        }
    }

    const auto partPath = qEnvironmentVariable("WINIX_MENU_PART");
    if (QFileInfo::exists(partPath)) {
        QWidget partHost;
        const auto result = KPluginFactory::instantiatePlugin<KParts::ReadOnlyPart>(KPluginMetaData(partPath), &partHost);
        if (auto *part = result.plugin) {
            partHost.resize(520, 390);
            partHost.show();
            part->openUrl(url);
            auto *hostedView = qobject_cast<WinixExplorerView *>(part->widget());
            auto *extension = KParts::NavigationExtension::childObject(part);
            if (hostedView && extension) {
                auto menuSignal = qOverload<const QPoint &, const KFileItemList &, const KParts::OpenUrlArguments &,
                                            KParts::NavigationExtension::PopupFlags,
                                            const KParts::NavigationExtension::ActionGroupMap &>(&KParts::NavigationExtension::popupMenu);
                QObject::connect(extension, menuSignal, &partHost, [&partHost](const QPoint &position, const auto &, const auto &, auto, const auto &groups) {
                    QMenu menu(&partHost);
                    menu.addAction(u"Host-provided Properties"_s);
                    for (const auto &actions : groups) {
                        menu.addActions(actions);
                    }
                    menu.exec(position);
                });
                open(u"F2-host-fixture"_s, [&] {
                    Q_EMIT hostedView->requestContextMenu(partHost.mapToGlobal(QPoint(200, 140)), {}, {}, url);
                });
            }
        } else {
            qWarning().noquote() << "The WinixExplorerPart host fixture could not load" << result.errorString;
        }
    }

    qInfo() << "Failures" << failures.size();
    return failures.isEmpty() ? 0 : 1;
}
