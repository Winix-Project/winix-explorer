// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QString>

namespace TcryptRequest
{
inline constexpr qsizetype maxSize = 16 * 1024;

inline QStringView blockAliasDirectory(QStringView source)
{
    for (const auto directory : {QStringView(u"/dev/disk/by-id/"), QStringView(u"/dev/disk/by-partuuid/")}) {
        if (source.startsWith(directory)) {
            const auto name = source.sliced(directory.size());
            if (!name.isEmpty() && name != u"." && name != u".." && !name.contains(u'/') && !name.contains(u'\0')) {
                return directory.chopped(1);
            }
            break;
        }
    }
    return {};
}
}
