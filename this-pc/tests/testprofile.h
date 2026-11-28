// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QByteArray>
#include <QDir>
#include <QFile>

// KService needs a menu definition even in a headless container. Keep it inside
// each test's own profile, including tests that replace the runner's XDG paths.
inline bool prepareApplicationMenu(const QString &configRoot)
{
    const QString directory = configRoot + QStringLiteral("/menus");
    if (!QDir().mkpath(directory)) {
        return false;
    }
    const QByteArray contents("<?xml version=\"1.0\"?><Menu><Name>Applications</Name>"
                              "<DefaultAppDirs/><DefaultDirectoryDirs/><Include><All/></Include></Menu>");
    for (const auto *name : {"applications.menu", "winix-test-applications.menu"}) {
        QFile menu(directory + QLatin1Char('/') + QLatin1String(name));
        if (!menu.open(QIODevice::WriteOnly) || menu.write(contents) != contents.size()) {
            return false;
        }
    }
    qputenv("XDG_MENU_PREFIX", "winix-test-");
    return true;
}
