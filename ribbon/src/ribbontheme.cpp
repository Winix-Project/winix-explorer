// SPDX-License-Identifier: GPL-2.0-or-later

#include "ribbontheme.h"
#include "plugins/experiencecolors.h"

#include <QFile>
#include <QFont>
#include <QPalette>

QColor Ribbon::accentColor(const QPalette &palette)
{
    return WinixExplorer::Colors::color("ribbon.accent", palette, QPalette::Highlight);
}

QColor Ribbon::fieldBorderColor(const QPalette &palette)
{
    return WinixExplorer::Colors::color("ribbon.fieldline", palette, QPalette::Mid);
}

QString Ribbon::styleSheet(const QPalette &palette, const QFont &font)
{
    using namespace Qt::StringLiterals;

    QFile file(u":/winixexplorer/ribbon/style.qss"_s);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const bool dark = palette.color(QPalette::Window).lightness() < 128;
    auto css = QString::fromUtf8(file.readAll());
    if (font.pointSizeF() > 0) {
        const auto points = font.pointSizeF();
        css.replace(u"@fontSize@"_s, QString::number(qMin(points, qMax(8.0, points - 2))) + u"pt"_s);
    } else {
        const auto pixels = font.pixelSize();
        css.replace(u"@fontSize@"_s, QString::number(qMin(pixels, qMax(11, pixels - 2))) + u"px"_s);
    }
    css.replace(u"@icons@"_s, dark ? u"dark"_s : u"light"_s);
    const auto replace = [&](const char *name, const char *role, QPalette::ColorRole nativeRole, QPalette::ColorGroup group = QPalette::Current) {
        css.replace(QString::fromLatin1(name), WinixExplorer::Colors::css(WinixExplorer::Colors::color(role, palette, nativeRole, group)));
    };
    replace("@tabs@", "ribbon.tabs", QPalette::Window);
    replace("@surface@", "ribbon.surface", QPalette::Window);
    replace("@field@", "ribbon.field", QPalette::Base);
    replace("@text@", "ribbon.text", QPalette::WindowText);
    replace("@muted@", "ribbon.muted", QPalette::PlaceholderText);
    replace("@disabled@", "ribbon.disabled", QPalette::WindowText, QPalette::Disabled);
    replace("@line@", "ribbon.line", QPalette::Mid);
    replace("@navigationLine@", "ribbon.navigationLine", QPalette::Mid);
    replace("@fieldline@", "ribbon.fieldline", QPalette::Mid);
    replace("@hover@", "ribbon.hover", QPalette::Highlight);
    replace("@selected@", "ribbon.selected", QPalette::Highlight);
    replace("@accent@", "ribbon.accent", QPalette::Highlight);

    replace("@hoverText@", "ribbon.text", QPalette::HighlightedText);
    return css;
}
