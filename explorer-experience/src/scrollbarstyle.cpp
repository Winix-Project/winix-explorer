// SPDX-License-Identifier: GPL-2.0-or-later

#include "scrollbarstyle.h"
#include "experiencecolors.h"
#include "tabpreferences.h"

#include <KColorUtils>
#include <KColorScheme>
#include <KConfigWatcher>
#include <QDockWidget>
#include <QMainWindow>
#include <QPainter>
#include <QProxyStyle>
#include <QScrollBar>
#include <QStyleOption>
#include <QTabBar>

namespace
{
using ScrollBarTarget = WinixExplorer::ExplorerExperiencePlugin::ScrollBarTarget;

bool isFolderTabBar(const QWidget *widget)
{
    return widget && widget->inherits("WinixExplorerTabBar");
}

QPalette paneDividerPalette(QPalette palette)
{
    const auto group = palette.currentColorGroup();
    const QColor background = KColorScheme(group, KColorScheme::View).background().color();
    if (WinixExplorer::Colors::dark()) {
        for (const auto role : {QPalette::Window, QPalette::WindowText}) {
            palette.setColor(group, role, KColorUtils::mix(palette.color(group, role), background, 0.5));
        }
    }
    return palette;
}

QColor paneDividerColor(const QPalette &palette)
{
    const auto divider = paneDividerPalette(palette);
    // Breeze 6.3's separator uses the same 20% text/window blend.
    return KColorUtils::mix(divider.color(QPalette::Window), divider.color(QPalette::WindowText), 0.2);
}

// Keep the separator exactly one device pixel at fractional scaling too.
void drawTabBottom(QPainter *painter, const QRect &rect, const QColor &color)
{
    const QTransform toDevice = painter->deviceTransform();
    QRectF strip = toDevice.mapRect(QRectF(rect));
    const int bottom = qRound(strip.bottom());
    strip.setLeft(qRound(strip.left()));
    strip.setRight(qRound(strip.right()));
    strip.setTop(bottom - 1);
    strip.setBottom(bottom);
    painter->fillRect(toDevice.inverted().mapRect(strip), color);
}

const QDockWidget *paneAtSeparator(const QMainWindow *window, const QRect &separator)
{
    const QRect adjacent = separator.adjusted(-1, 0, 1, 0);
    const auto paneNames = {QLatin1String("placesDock"), QLatin1String("foldersDock"), QLatin1String("winixPreviewDock"), QLatin1String("infoDock")};
    for (const auto &name : paneNames) {
        const auto *dock = window->findChild<QDockWidget *>(name, Qt::FindDirectChildrenOnly);
        if (dock && dock->isVisible() && !dock->isFloating() && adjacent.intersects(dock->geometry())) {
            return dock;
        }
    }
    return nullptr;
}

class BreezeStyle final : public QProxyStyle
{
public:
    BreezeStyle(QStyle *baseStyle, ScrollBarTarget target)
        : QProxyStyle(baseStyle)
        , m_target(target)
        , m_tabWatcher(KConfigWatcher::create(ExplorerExperience::tabPreferences()))
        , m_underlineActiveTab(ExplorerExperience::underlineActiveFolderTab())
    {
        setObjectName(baseStyle->objectName());
        connect(m_tabWatcher.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &group, const QByteArrayList &keys) {
            if (group.name() != QLatin1String("ExplorerExperience") || !keys.contains(QByteArrayLiteral("UnderlineActiveFolderTab"))) {
                return;
            }
            m_underlineActiveTab = ExplorerExperience::underlineActiveFolderTab();
            for (auto *widget : QApplication::allWidgets()) {
                if (isFolderTabBar(widget)) widget->update();
            }
        });
    }

    void drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *painter, const QWidget *widget) const override
    {
        if (element == PE_FrameTabBarBase && option && isFolderTabBar(widget)) {
            const auto *base = qstyleoption_cast<const QStyleOptionTabBarBase *>(option);
            if (base && base->shape == QTabBar::RoundedNorth) {
                painter->fillRect(option->rect, option->palette.window());
                drawTabBottom(painter, option->rect, paneDividerColor(option->palette));
                return;
            }
        }
        const auto *window = element == PE_IndicatorDockWidgetResizeHandle ? qobject_cast<const QMainWindow *>(widget) : nullptr;
        const auto *pane = window && option && option->rect.width() == 1 && option->rect.height() > 1 ? paneAtSeparator(window, option->rect) : nullptr;
        if (!pane) {
            QProxyStyle::drawPrimitive(element, option, painter, widget);
            return;
        }

        // Blend both palette colors Breeze uses for the divider toward the file-view background.
        QStyleOption divider(*option);
        divider.palette = paneDividerPalette(divider.palette);

        // At fractional scale, Breeze's one logical pixel can cover two device columns.
        const QTransform toDevice = painter->deviceTransform();
        const QRectF deviceRect = toDevice.mapRect(QRectF(option->rect));
        const int firstColumn = qRound(deviceRect.left());
        const int endColumn = qRound(deviceRect.right());
        if (endColumn - firstColumn <= 1) {
            QProxyStyle::drawPrimitive(element, &divider, painter, widget);
            return;
        }

        const bool paneOnLeft = pane->geometry().right() < option->rect.left();
        const QRectF line(paneOnLeft ? endColumn - 1 : firstColumn, deviceRect.top(), 1, deviceRect.height());
        const QRectF padding(paneOnLeft ? firstColumn : firstColumn + 1, deviceRect.top(), endColumn - firstColumn - 1, deviceRect.height());
        const QTransform fromDevice = toDevice.inverted();
        // Extend the dock background to the narrow line so no second stripe shows through.
        painter->fillRect(fromDevice.mapRect(padding), pane->palette().window());
        painter->save();
        painter->setClipRect(fromDevice.mapRect(line), Qt::IntersectClip);
        QProxyStyle::drawPrimitive(element, &divider, painter, widget);
        painter->restore();
    }

    void drawComplexControl(ComplexControl control, const QStyleOptionComplex *option, QPainter *painter, const QWidget *widget) const override
    {
        if (control == CC_ScrollBar && option && !option->state.testFlag(State_Horizontal) && option->direction == Qt::LeftToRight && m_target(widget)) {
            // Breeze draws a one-pixel separator along the left edge of the vertical scrollbar.
            painter->save();
            painter->setClipRect(option->rect.adjusted(1, 0, 0, 0), Qt::IntersectClip);
            QProxyStyle::drawComplexControl(control, option, painter, widget);
            painter->restore();
            return;
        }
        QProxyStyle::drawComplexControl(control, option, painter, widget);
    }

    void drawControl(ControlElement element, const QStyleOption *option, QPainter *painter, const QWidget *widget) const override
    {
        if (element == CE_TabBarTabShape && isFolderTabBar(widget)) {
            const auto *tab = qstyleoption_cast<const QStyleOptionTab *>(option);
            if (tab && tab->shape == QTabBar::RoundedNorth) {
                if (!m_underlineActiveTab) {
                    QProxyStyle::drawControl(element, option, painter, widget);
                    drawTabBottom(painter, widget->rect(), paneDividerColor(tab->palette));
                    return;
                }
                const bool selected = tab->state.testFlag(State_Selected);
                // Keep Breeze's native rounded frame. Its selected-tab top band
                // is a separate Highlight fill; suppress that fill so the top
                // keeps the same thin outline as the two sides.
                QStyleOptionTab framed(*tab);
                if (selected) framed.palette.setColor(QPalette::Highlight, Qt::transparent);
                QProxyStyle::drawControl(element, &framed, painter, widget);
                if (selected) {
                    // Ribbon uses 2 logical pixels; retain fractional coverage for a thinner 1.5-pixel line.
                    const QRectF underline(tab->rect);
                    const auto transform = painter->deviceTransform();
                    QRectF strip = transform.mapRect(underline);
                    const int bottom = qRound(strip.bottom());
                    strip.setLeft(qRound(strip.left()));
                    strip.setRight(qRound(strip.right()));
                    strip.setTop(bottom - 1.5 * transform.m22());
                    strip.setBottom(bottom);
                    painter->save();
                    painter->setRenderHint(QPainter::Antialiasing);
                    painter->fillRect(transform.inverted().mapRect(strip), WinixExplorer::Colors::color("ribbon.accent", tab->palette, QPalette::Highlight));
                    painter->restore();
                }
                // Tab rectangles overlap the base differently from the native selected frame.
                // Anchor the independent divider to the strip, including under the selected tab.
                drawTabBottom(painter, widget->rect(), paneDividerColor(tab->palette));
                return;
            }
        }
        const auto *bar = element == CE_ScrollBarSlider ? qobject_cast<const QScrollBar *>(widget) : nullptr;
        const auto *slider = bar ? qstyleoption_cast<const QStyleOptionSlider *>(option) : nullptr;
        if (!slider || !m_target(bar)) {
            QProxyStyle::drawControl(element, option, painter, widget);
            return;
        }

        if (WinixExplorer::Colors::dark()) {
            drawDarkThumb(*slider, painter, bar);
            return;
        }
        if (slider->orientation != Qt::Vertical) {
            QProxyStyle::drawControl(element, option, painter, widget);
            return;
        }

        const auto &thumb = *slider;
        // Breeze centers an eight-logical-pixel thumb in the track, inside its separator.
        constexpr int breezeThumbWidth = 8;
        constexpr qreal thumbWidth = 5.6;
        const QRect track = thumb.direction == Qt::RightToLeft ? thumb.rect.adjusted(0, 0, -1, 0) : thumb.rect.adjusted(1, 0, 0, 0);
        const int breezeThumbLeft = track.left() + (track.width() - breezeThumbWidth) / 2;
        const QTransform toDevice = painter->deviceTransform();
        const qreal scale = toDevice.m11();
        const qreal deviceLeft = toDevice.map(QPointF(breezeThumbLeft, 0)).x();
        const int deviceWidth = qMax(1, qRound(thumbWidth * scale));
        const int alignedLeft = qRound(deviceLeft + (breezeThumbWidth * scale - deviceWidth) / 2);

        // Snap the paint to whole device columns while Qt retains the full drag target.
        painter->save();
        painter->translate(breezeThumbLeft + (alignedLeft - deviceLeft) / scale, 0);
        painter->scale(deviceWidth / (breezeThumbWidth * scale), 1);
        painter->translate(-breezeThumbLeft, 0);
        QProxyStyle::drawControl(element, &thumb, painter, widget);
        painter->restore();
    }

private:
    void drawDarkThumb(const QStyleOptionSlider &slider, QPainter *painter, const QScrollBar *bar) const
    {
        const bool enabled = slider.state.testFlag(State_Enabled);
        // Keep the expanded feedback while dragging, including outside the track.
        const bool interacting = enabled && (slider.state.testFlag(State_MouseOver) || bar->isSliderDown());
        const char *role = !enabled ? "scrollbar.disabled" : interacting ? "scrollbar.hover" : "scrollbar.thumb";
        const auto group = enabled ? slider.palette.currentColorGroup() : QPalette::Disabled;
        const QColor fill = WinixExplorer::Colors::color(role, slider.palette, QPalette::WindowText, group);
        constexpr qreal restingThickness = 5.6;
        const qreal thickness = restingThickness + (interacting ? 2.0 : 0.0);
        const bool horizontal = slider.orientation == Qt::Horizontal;
        const QRect track = horizontal ? slider.rect.adjusted(0, 1, 0, 0)
            : slider.direction == Qt::RightToLeft ? slider.rect.adjusted(0, 0, -1, 0) : slider.rect.adjusted(1, 0, 0, 0);

        // Snap the painted thickness to device pixels; native hit testing and
        // scrollbar extent stay untouched, so hovering cannot reflow the view.
        const QTransform toDevice = painter->deviceTransform();
        QRectF deviceRect = toDevice.mapRect(QRectF(track));
        const qreal scale = horizontal ? toDevice.m22() : toDevice.m11();
        const int width = qMax(1, qRound(thickness * scale));
        if (horizontal) {
            deviceRect.setTop(qRound(deviceRect.center().y() - width / 2.0));
            deviceRect.setHeight(width);
        } else {
            deviceRect.setLeft(qRound(deviceRect.center().x() - width / 2.0));
            deviceRect.setWidth(width);
        }
        const QRectF handle = toDevice.inverted().mapRect(deviceRect);
        const qreal radius = qMin(handle.width(), handle.height()) / 2.0;
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(fill);
        painter->drawRoundedRect(handle, radius, radius);
        painter->restore();
    }

    ScrollBarTarget m_target;
    KConfigWatcher::Ptr m_tabWatcher;
    bool m_underlineActiveTab;
};
}

QStyle *ExplorerExperience::createScrollBarStyle(QStyle *baseStyle, ScrollBarTarget target)
{
    if (baseStyle->name().compare(QLatin1String("breeze"), Qt::CaseInsensitive) != 0) {
        return nullptr;
    }
    return new BreezeStyle(baseStyle, target);
}
