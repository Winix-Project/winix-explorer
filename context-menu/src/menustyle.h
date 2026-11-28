// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "menureview.h"

#include <QProxyStyle>

namespace ContextMenu
{
class MenuStyle final : public QProxyStyle
{
public:
    MenuStyle();
    void prepare(QMenu &menu, const Layout &layout);

    int pixelMetric(PixelMetric metric, const QStyleOption *option, const QWidget *widget) const override;
    int styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget, QStyleHintReturn *data) const override;
    QSize sizeFromContents(ContentsType type, const QStyleOption *option, const QSize &size, const QWidget *widget) const override;
    void drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *painter, const QWidget *widget) const override;
    void drawControl(ControlElement element, const QStyleOption *option, QPainter *painter, const QWidget *widget) const override;

    static const Row &row(const QMenu &menu, const QAction *action);
};
}
