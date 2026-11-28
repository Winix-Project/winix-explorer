// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <KContextualHelpButton>
#include <QIcon>
#include <QPainter>

namespace WinixExplorer
{
class InformationButton final : public KContextualHelpButton
{
public:
    InformationButton(const QString &text, QWidget *context, QWidget *parent)
        : KContextualHelpButton(text, context, parent)
    {
        setIcon(QIcon());
        setFixedSize(24, 24);
    }
protected:
    void paintEvent(QPaintEvent *event) override
    {
        KContextualHelpButton::paintEvent(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(palette().color(QPalette::ButtonText), 1.2));
        const QPointF center = rect().center();
        painter.drawEllipse(center, 6.5, 6.5);
        auto textFont = font();
        textFont.setBold(true);
        textFont.setPixelSize(11);
        painter.setFont(textFont);
        painter.drawText(QRectF(center.x() - 6.5, center.y() - 7.5, 13, 14), Qt::AlignCenter, QStringLiteral("i"));
    }
};
}
