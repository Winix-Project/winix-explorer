// SPDX-License-Identifier: GPL-2.0-or-later

#include "menustyle.h"
#include "experiencecolors.h"
#include "contextmenuplugin.h"

#include <QAction>
#include <QColor>
#include <QGuiApplication>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QStyleFactory>
#include <QStyleOptionMenuItem>
#include <QVariant>

namespace ContextMenu
{
namespace
{
constexpr auto layoutProperty = "winixexplorerXplorerMenuLayout";
// The classic menu keeps the same text column when an action has no icon.
constexpr int labelInset = 32;
constexpr int menuIconSize = 16;
constexpr int stateIndicatorOffset = 11;
constexpr int trailingPadding = 6;
constexpr int submenuIndicatorWidth = 16;
constexpr int rowHeight = 25;
constexpr int textHeight = 12;
constexpr int minimumWidth = 220;
constexpr qreal cornerRadius = 3.5;

struct MenuColors {
    QColor background;
    QColor border;
    QColor hover;
    QColor text;
    QColor muted;
    QColor separator;
};

MenuColors colors(const QPalette &palette)
{
    using WinixExplorer::Colors::color;
    return {color("menu.background", palette, QPalette::Window), color("menu.border", palette, QPalette::Mid),
            color("menu.hover", palette, QPalette::Highlight), color("menu.text", palette, QPalette::WindowText),
            color("menu.disabled", palette, QPalette::WindowText, QPalette::Disabled), color("menu.separator", palette, QPalette::Mid)};
}
}

MenuStyle::MenuStyle()
    : QProxyStyle(QStyleFactory::create(QStringLiteral("Fusion")))
{
}

void MenuStyle::prepare(QMenu &menu, const Layout &layout)
{
    menu.setProperty(layoutProperty, QVariant::fromValue(reinterpret_cast<quintptr>(&layout)));
    menu.setAttribute(Qt::WA_TranslucentBackground);
    auto font = menu.font();
    font.setPixelSize(textHeight);
    menu.setFont(font);
    menu.setStyle(this);
}

const Row &MenuStyle::row(const QMenu &menu, const QAction *action)
{
    const auto *layout = reinterpret_cast<const Layout *>(menu.property(layoutProperty).value<quintptr>());
    static const Row ordinary;
    if (!layout) {
        return ordinary;
    }
    const auto it = layout->rows.constFind(action);
    return it == layout->rows.cend() ? ordinary : it.value();
}

int MenuStyle::pixelMetric(PixelMetric metric, const QStyleOption *option, const QWidget *widget) const
{
    switch (metric) {
    case PM_MenuPanelWidth: return 1;
    case PM_MenuHMargin: return 2;
    case PM_MenuVMargin: return 3;
    case PM_SubMenuOverlap: return -3;
    default: return QProxyStyle::pixelMetric(metric, option, widget);
    }
}

int MenuStyle::styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget, QStyleHintReturn *data) const
{
    switch (hint) {
    case SH_Menu_SloppySubMenus:
    case SH_Menu_Scrollable: return 1;
    case SH_Menu_SubMenuPopupDelay: return 260;
    default: return QProxyStyle::styleHint(hint, option, widget, data);
    }
}

QSize MenuStyle::sizeFromContents(ContentsType type, const QStyleOption *option, const QSize &size, const QWidget *widget) const
{
    const auto *item = qstyleoption_cast<const QStyleOptionMenuItem *>(option);
    if (type != CT_MenuItem || !item) {
        return QProxyStyle::sizeFromContents(type, option, size, widget);
    }
    const auto *menu = qobject_cast<const QMenu *>(widget);
    // QMenu adds the widest shortcut/hint after asking for every row's size.
    // Reserve no space for hints that this renderer intentionally does not draw.
    int hiddenHintWidth = 0;
    auto text = item->text.section(u'\t', 0, 0);
    if (menu) {
        for (const auto *action : menu->actions()) {
            if (!action->isVisible() || action->isSeparator()) {
                continue;
            }
            const auto hint = action->text().contains(u'\t') ? action->text().section(u'\t', 1)
                : action->isShortcutVisibleInContextMenu() ? action->shortcut().toString(QKeySequence::NativeText) : QString{};
            hiddenHintWidth = qMax(hiddenHintWidth, menu->fontMetrics().horizontalAdvance(hint));
        }
    }
    if (item->menuItemType == QStyleOptionMenuItem::Separator && item->text.isEmpty()) {
        return {qMax(1, minimumWidth - hiddenHintWidth), 6};
    }
    const auto flags = Qt::TextHideMnemonic | Qt::TextSingleLine;
    auto font = item->font;
    font.setBold(item->menuItemType == QStyleOptionMenuItem::DefaultItem);
    const auto textWidth = QFontMetrics(font).size(flags, text).width();
    const int contentWidth = textWidth + labelInset + trailingPadding + submenuIndicatorWidth;
    return {qMax(1, qMax(minimumWidth, contentWidth) - hiddenHintWidth), qMax(rowHeight, item->fontMetrics.height() + 5)};
}

void MenuStyle::drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *painter, const QWidget *widget) const
{
    if (element == PE_PanelMenu) {
        const auto theme = colors(option->palette);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setBrush(theme.background);
        const qreal stroke = 1.0 / painter->device()->devicePixelRatioF();
        const qreal inset = stroke / 2;
        painter->setPen(QPen(theme.border, stroke));
        painter->drawRoundedRect(QRectF(option->rect).adjusted(inset, inset, -inset, -inset), cornerRadius, cornerRadius);
        painter->restore();
    } else if (element != PE_FrameMenu) {
        QProxyStyle::drawPrimitive(element, option, painter, widget);
    }
}

void MenuStyle::drawControl(ControlElement element, const QStyleOption *option, QPainter *painter, const QWidget *widget) const
{
    const auto *item = qstyleoption_cast<const QStyleOptionMenuItem *>(option);
    const auto *menu = qobject_cast<const QMenu *>(widget);
    if (element != CE_MenuItem || !item || !menu) {
        QProxyStyle::drawControl(element, option, painter, widget);
        return;
    }
    const auto *action = menu->actionAt(item->rect.center());
    const auto &presentation = row(*menu, action);
    const auto surface = menu->property(WinixExplorer::ContextMenu::surfaceProperty).toString();
    const bool fileMenuOpen = action && action == menu->defaultAction()
        && (surface == QLatin1String("A2") || surface == QLatin1String("A8") || surface == QLatin1String("A9.file")
            || surface == QLatin1String("A10"));
    const auto theme = colors(item->palette);
    const auto rect = item->rect;
    painter->save();
    painter->setClipRect(rect, Qt::IntersectClip);
    if (item->menuItemType == QStyleOptionMenuItem::Separator && item->text.isEmpty()) {
        const qreal stroke = 1.0 / painter->device()->devicePixelRatioF();
        painter->setPen(QPen(theme.separator, stroke));
        painter->drawLine(rect.left() + 4, rect.center().y(), rect.right() - 4, rect.center().y());
        painter->restore();
        return;
    }

    const bool enabled = item->state.testFlag(State_Enabled);
    if (enabled && item->state.testFlag(State_Selected)) {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setBrush(theme.hover);
        painter->setPen(Qt::NoPen);
        painter->drawRoundedRect(QRectF(rect), 2, 2);
        painter->restore();
    }
    const auto textColor = enabled ? (!WinixExplorer::Colors::dark() && item->state.testFlag(State_Selected)
        ? item->palette.color(QPalette::HighlightedText) : theme.text) : theme.muted;

    const auto leading = [&](QRect logical) { return visualRect(item->direction, rect, logical); };
    const int trailingInset = trailingPadding + (item->menuItemType == QStyleOptionMenuItem::SubMenu ? submenuIndicatorWidth : 0);
    const auto labelRect = rect.adjusted(labelInset, 0, -trailingInset, 0);
    // Qt separates the menu label and the shortcut hint with a tab.
    const auto label = item->text.section(u'\t', 0, 0);
    const int textAlign = item->direction == Qt::RightToLeft ? Qt::AlignRight : Qt::AlignLeft;
    auto font = item->font;
    font.setBold(action && action == menu->defaultAction());
    painter->setFont(font);
    const auto mnemonic = QGuiApplication::keyboardModifiers().testFlag(Qt::AltModifier) ? Qt::TextShowMnemonic : Qt::TextHideMnemonic;
    painter->setPen(textColor);
    painter->drawText(leading(labelRect), textAlign | Qt::AlignAbsolute | Qt::AlignVCenter | Qt::TextSingleLine | mnemonic,
                      item->fontMetrics.elidedText(label, Qt::ElideRight, qMax(0, labelRect.width()), Qt::TextShowMnemonic));

    painter->setRenderHint(QPainter::Antialiasing);
    if (item->checked) {
        const auto mark = leading(QRect(rect.left() + stateIndicatorOffset, rect.center().y() - 5, 10, 10));
        if (presentation.radioIndicator || item->checkType == QStyleOptionMenuItem::Exclusive) {
            painter->setBrush(textColor);
            painter->setPen(Qt::NoPen);
            painter->drawEllipse(mark.center(), 3, 3);
        } else {
            painter->setPen(QPen(textColor, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter->drawPolyline(QPolygonF{QPointF(mark.left() + 1, mark.top() + 5),
                                            QPointF(mark.left() + 4, mark.top() + 8),
                                            QPointF(mark.right(), mark.top() + 2)});
        }
    } else if (action && !fileMenuOpen && !presentation.suppressIcon
               && (presentation.showIcon || WinixExplorer::ContextMenu::isOpenWithApplication(*action))) {
        const auto iconRect = leading(QRect(rect.left() + (labelInset - menuIconSize) / 2,
                                            rect.top() + (rect.height() - menuIconSize) / 2,
                                            menuIconSize, menuIconSize));
        action->icon().paint(painter, iconRect, Qt::AlignCenter, enabled ? QIcon::Normal : QIcon::Disabled);
    }
    if (item->menuItemType == QStyleOptionMenuItem::SubMenu) {
        const auto center = leading(QRect(rect.right() - trailingPadding - 10, rect.center().y() - 4, 9, 9)).center();
        const int direction = item->direction == Qt::RightToLeft ? -1 : 1;
        const qreal stroke = 1.0 / painter->device()->devicePixelRatioF();
        painter->setPen(QPen(textColor, stroke, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
        painter->drawPolyline(QPolygonF{QPointF(center.x() - 2 * direction, center.y() - 4),
                                        QPointF(center.x() + 2 * direction, center.y()),
                                        QPointF(center.x() - 2 * direction, center.y() + 4)});
    }
    painter->restore();
}
}
