// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <KConfigGroup>
#include <KLocalizedString>
#include <KSharedConfig>
#include <QDir>
#include <QIcon>

// Shared with the optional dashboard without linking it to the host library.
namespace WinixExplorer::ThisPcAppearance
{
inline KConfigGroup config()
{
    return KSharedConfig::openConfig()->group(QStringLiteral("This PC"));
}

inline QString defaultName()
{
    return i18ndc("winixexplorer", "@title virtual location for personal folders and drives", "This PC");
}

inline QString name()
{
    const QString value = config().readEntry("Name", QString()).trimmed();
    return value.isEmpty() ? defaultName() : value;
}

inline QString defaultIconSource()
{
    return QStringLiteral(":/winixexplorer/sidebar/computer.svg");
}

inline QString iconSource()
{
    return config().readEntry("Icon", defaultIconSource());
}

inline QIcon iconForSource(const QString &source)
{
    return source.startsWith(QLatin1Char(':')) || QDir::isAbsolutePath(source) ? QIcon(source) : QIcon::fromTheme(source);
}

inline QIcon icon()
{
    const auto selected = iconForSource(iconSource());
    return selected.isNull() ? QIcon(defaultIconSource()) : selected;
}
}
