// SPDX-License-Identifier: GPL-2.0-or-later
#include "thispcitemdelegate.h"
#include "thispcmodel.h"
#include "plugins/experiencecolors.h"
#include <QListView>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
using WinixExplorer::LocationPage;
namespace ThisPc
{
namespace
{
void drawUsage(const QStyleOptionViewItem &option, QPainter *painter, const QRect &rect, double usedFraction, bool lowSpace)
{
    if (rect.isEmpty()) {
        return;
    }

    const qreal radius = rect.height() / 2.0;
    const QRect fill(rect.topLeft(), QSize(qRound(rect.width() * usedFraction), rect.height()));
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(Qt::NoPen);
    painter->setBrush(WinixExplorer::Colors::color("storage.track", option.palette, QPalette::Mid));
    painter->drawRoundedRect(rect, radius, radius);
    if (!fill.isEmpty()) {
        // Qt reduces the horizontal radius of narrow fills, so they can protrude past the track.
        if (fill.width() < rect.height()) {
            QPainterPath track;
            track.addRoundedRect(rect, radius, radius);
            painter->setClipPath(track, Qt::IntersectClip);
        }
        painter->setBrush(lowSpace ? (WinixExplorer::Colors::dark() ? WinixExplorer::Colors::color("storage.low", option.palette) : WinixExplorer::Colors::semantic("negative", option.palette)) : WinixExplorer::Colors::color("storage.used", option.palette, QPalette::Highlight));
        painter->drawRoundedRect(QStyle::visualRect(option.direction, rect, fill), radius, radius);
    }
    painter->restore();
}

}

EntryDelegate::EntryDelegate(QWidget *parent, bool cards)
    : QStyledItemDelegate(parent)
    , m_cards(cards)
{
}

QSize EntryDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    if (m_cards) {
        return static_cast<const QListView *>(parent())->gridSize();
    }
    auto size = QStyledItemDelegate::sizeHint(option, index);
    if (m_mode == LocationPage::ExplorerDetailsView) {
        size.setHeight(std::max({option.fontMetrics.height(), option.decorationSize.height(), usageBarHeight}) + 6);
    }
    return size;
}

void EntryDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    const auto usage = index.data(UsageRole);
    const bool lowSpace = index.data(LowSpaceRole).toBool();
    const bool isDeviceName = index.column() == NameColumn && index.parent().row() > 0;
    if (!m_cards) {
        if (isDeviceName) {
            QStyleOptionViewItem item(option);
            initStyleOption(&item, index);
            item.textElideMode = Qt::ElideMiddle;
            // Compose the emblems before the style draws the icon at its row position.
            const QPixmap pixmap = item.icon.pixmap(item.decorationSize, option.widget->devicePixelRatioF());
            item.icon = QIcon(pixmap);
            item.icon.addPixmap(pixmap, QIcon::Selected);
            option.widget->style()->drawControl(QStyle::CE_ItemViewItem, &item, painter, option.widget);
        } else {
            QStyledItemDelegate::paint(painter, option, index);
        }
        if (index.column() == UsageColumn && usage.isValid()) {
            const QRect rect = option.rect.adjusted(8, 0, -8, 0);
            const QRect bar(rect.left(), rect.top() + (rect.height() - usageBarHeight) / 2, rect.width(), usageBarHeight);
            drawUsage(option, painter, bar, usage.toDouble(), lowSpace);
        }
        return;
    }

    QStyleOptionViewItem panel(option);
    initStyleOption(&panel, index);
    const QIcon icon = panel.icon;
    const QString name = panel.text;
    panel.text.clear();
    panel.icon = QIcon();
    panel.features.setFlag(QStyleOptionViewItem::HasDisplay, false);
    panel.features.setFlag(QStyleOptionViewItem::HasDecoration, false);

    painter->save();
    painter->setClipRect(option.rect);
    option.widget->style()->drawControl(QStyle::CE_ItemViewItem, &panel, painter, option.widget);

    const QRect content = option.rect.adjusted(8, 3, -8, -3);
    const int iconSize = std::min({option.decorationSize.width(), content.height(), content.width() / 2});
    const QRect iconRect(content.left(), content.center().y() - iconSize / 2, iconSize, iconSize);
    const QRect visualIconRect = QStyle::visualRect(option.direction, content, iconRect);
    if (isDeviceName) {
        const QPixmap pixmap = icon.pixmap(iconRect.size(), option.widget->devicePixelRatioF());
        option.widget->style()->drawItemPixmap(painter, visualIconRect, Qt::AlignCenter, pixmap);
    } else {
        icon.paint(painter, visualIconRect);
    }

    const QRect label = QStyle::visualRect(option.direction, content, content.adjusted(iconSize + 8, 0, 0, 0));
    const auto alignment = QStyle::visualAlignment(option.direction, Qt::AlignLeft) | Qt::AlignVCenter;
    QString status = index.data(StatusTextRole).toString();
    const QString location = index.data(LocationTextRole).toString();
    const bool contentMode = m_mode == LocationPage::ContentView;
    if (m_mode == LocationPage::TilesView && status.isEmpty()) {
        status = location;
    }
    const bool showLocation = contentMode && !location.isEmpty() && location != status;
    const int line = option.fontMetrics.height();
    const int gap = usage.isValid() ? usageBarHeight + 2 * usageBarSpacing : 0;
    const int textHeight = line * (1 + !status.isEmpty() + showLocation) + gap;
    const int y = label.center().y() - textHeight / 2;
    painter->setPen(option.palette.color(option.state & QStyle::State_Selected ? QPalette::HighlightedText : QPalette::Text));
    const auto elide = isDeviceName ? Qt::ElideMiddle : Qt::ElideRight;
    painter->drawText(QRect(label.left(), y, label.width(), line), alignment, option.fontMetrics.elidedText(name, elide, label.width()));
    if (!status.isEmpty()) {
        if (usage.isValid()) {
            const QRect bar(label.left(), y + line + usageBarSpacing, label.width(), usageBarHeight);
            drawUsage(option, painter, bar, usage.toDouble(), lowSpace);
        }
        painter->drawText(QRect(label.left(), y + line + gap, label.width(), line),
                          alignment,
                          option.fontMetrics.elidedText(status, Qt::ElideRight, label.width()));
    }
    if (showLocation) {
        painter->setPen(option.palette.color(option.state & QStyle::State_Selected ? QPalette::HighlightedText : QPalette::PlaceholderText));
        painter->drawText(QRect(label.left(), y + line * (1 + !status.isEmpty()) + gap, label.width(), line),
                          alignment, option.fontMetrics.elidedText(location, Qt::ElideMiddle, label.width()));
    }
    painter->restore();
}

}
