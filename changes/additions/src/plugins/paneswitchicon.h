// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QGuiApplication>
#include <QIcon>
#include <QIconEngine>
#include <QPainter>
#include <QPalette>

namespace WinixExplorer
{
// Vector arrows follow the current application palette, including live theme changes.
class PaneSwitchIconEngine final : public QIconEngine
{
public:
    QIconEngine *clone() const override { return new PaneSwitchIconEngine; }

    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override
    {
        QPixmap pixels(size);
        pixels.fill(Qt::transparent);
        QPainter painter(&pixels);
        paint(&painter, QRect(QPoint(), size), mode, state);
        return pixels;
    }

    void paint(QPainter *painter, const QRect &rect, QIcon::Mode mode, QIcon::State) override
    {
        const auto palette = QGuiApplication::palette();
        const auto group = mode == QIcon::Disabled ? QPalette::Disabled : QPalette::Active;
        auto color = palette.color(group, QPalette::ButtonText);
        color.setAlphaF(color.alphaF() * 0.70);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        const auto side = qMin(rect.width(), rect.height());
        painter->translate(rect.center().x() - side / 2.0 + 0.5, rect.center().y() - side / 2.0 + 0.5);
        painter->scale(side / 16.0, side / 16.0);
        painter->setPen(QPen(color, 1.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter->drawLine(QPointF(2, 5), QPointF(14, 5));
        painter->drawPolyline(QPolygonF{QPointF(11, 2), QPointF(14, 5), QPointF(11, 8)});
        painter->drawLine(QPointF(14, 11), QPointF(2, 11));
        painter->drawPolyline(QPolygonF{QPointF(5, 8), QPointF(2, 11), QPointF(5, 14)});
        painter->restore();
    }
};

inline QIcon paneSwitchIcon()
{
    return QIcon(new PaneSwitchIconEngine);
}
}
