// SPDX-License-Identifier: GPL-2.0-or-later

#include "fileshortcut.h"

#include <KConfigGroup>
#include <KDesktopFile>
#include <KFileItem>
#include <KLocalizedString>

#include <QFile>
#include <QFileInfo>

namespace WinixExplorer::FileShortcut
{
QString writableLocalDirectory(const QUrl &url)
{
    if (!url.isLocalFile()) {
        return {};
    }
    const QFileInfo folder(url.toLocalFile());
    return folder.isDir() && folder.isWritable() && folder.isExecutable() ? folder.filePath() : QString();
}

bool create(const QDir &destination, const QUrl &source, QUrl *createdUrl)
{
    using namespace Qt::StringLiterals;

    if (createdUrl) {
        *createdUrl = {};
    }
    const QUrl target = source.adjusted(QUrl::RemovePassword | QUrl::StripTrailingSlash);
    const QString base = i18nc("@label The name of a shortcut, %1 is the target file or folder name", "%1 - Shortcut", target.fileName());
    QString name = base;
    QFile file;
    for (int number = 2;; ++number) {
        file.setFileName(destination.filePath(name + u".desktop"));
        // Reserve the name exclusively so other windows and dangling links count as existing entries.
        if (file.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
            break;
        }
        const QFileInfo existing(file.fileName());
        if (!existing.exists() && !existing.isSymLink()) {
            return false;
        }
        name = u"%1 (%2)"_s.arg(base).arg(number);
    }
    file.close();

    KDesktopFile shortcut(file.fileName());
    auto entry = shortcut.desktopGroup();
    entry.writeEntry("Type", u"Link"_s);
    entry.writeEntry("Name", name);
    entry.writeEntry("Icon", KFileItem(target).iconName());
    entry.writeEntry("URL", target.toString(QUrl::FullyEncoded));
    if (shortcut.sync()) {
        if (createdUrl) {
            *createdUrl = QUrl::fromLocalFile(file.fileName());
        }
        return true;
    }
    shortcut.markAsClean();
    file.remove();
    return false;
}
}
