// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "plugins/thispcplugin.h"
#include <QStyledItemDelegate>

namespace ThisPc
{
inline constexpr int usageBarHeight = 14;
inline constexpr int usageBarSpacing = 2;

class EntryDelegate final : public QStyledItemDelegate
{
public:
    EntryDelegate(QWidget *parent, bool cards);
    void setMode(WinixExplorer::LocationPage::Mode mode) { m_mode = mode; }
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
private:
    const bool m_cards;
    WinixExplorer::LocationPage::Mode m_mode = WinixExplorer::LocationPage::IconsView;
};
}
