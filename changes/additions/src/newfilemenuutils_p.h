/*
 * SPDX-FileCopyrightText: 2017 Anthony Fieroni <bvbfan@abv.bg>
 * SPDX-FileCopyrightText: 2022 Ahmad Samir <a.samirh78@gmail.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */
#pragma once
#include <QDir>
#include <QString>
namespace Utils
{
inline bool isAbsoluteLocalPath(const QString &path)
{
    return !path.startsWith(QLatin1Char(':')) && QDir::isAbsolutePath(path);
}
inline QString concatPaths(const QString &first, const QString &second)
{
    Q_ASSERT(!second.startsWith(QLatin1Char('/')));
    if (first.isEmpty() || first.endsWith(QLatin1Char('/'))) {
        return first + second;
    }
    return first + QLatin1Char('/') + second;
}
}
