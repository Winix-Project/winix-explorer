// SPDX-License-Identifier: GPL-2.0-or-later

#include "foldersettings.h"

#include <KConfigGroup>
#include <KLocalizedString>

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QLockFile>
#include <QSet>
#include <QStandardPaths>

#include <algorithm>
#include <array>
#include <utility>

namespace
{
const auto hiddenFoldersGroup = QStringLiteral("This PC Hidden Folders");
const auto addedFoldersGroup = QStringLiteral("This PC Added Folders");
const auto personalFoldersGroup = QStringLiteral("This PC Personal Folder Overrides");

bool lockSettings(QLockFile &lock, const QString &path)
{
    return QDir().mkpath(QFileInfo(path).absolutePath()) && lock.tryLock(50);
}

struct PersonalFolder {
    QStandardPaths::StandardLocation location;
    const char *key;
    const char *icon;
    QString name;

    QStringList defaults() const
    {
        return {QDir::cleanPath(QStandardPaths::writableLocation(location)), name, QString::fromLatin1(icon)};
    }
};

std::array<PersonalFolder, 6> personalFolders()
{
    return {{
        {QStandardPaths::DesktopLocation, "Desktop", "user-desktop", i18nc("@item personal folder", "Desktop")},
        {QStandardPaths::DocumentsLocation, "Documents", "folder-documents", i18nc("@item personal folder", "Documents")},
        {QStandardPaths::DownloadLocation, "Downloads", "folder-downloads", i18nc("@item personal folder", "Downloads")},
        {QStandardPaths::MusicLocation, "Music", "folder-music", i18nc("@item personal folder", "Music")},
        {QStandardPaths::PicturesLocation, "Pictures", "folder-pictures", i18nc("@item personal folder", "Pictures")},
        {QStandardPaths::MoviesLocation, "Videos", "folder-videos", i18nc("@item personal folder", "Videos")},
    }};
}

QStringList personalFolderValues(QStringList defaults, const QStringList &overrides)
{
    for (qsizetype i = 0; i < defaults.size(); ++i) {
        if (i < overrides.size() && !overrides[i].isEmpty()) {
            defaults[i] = overrides[i];
        }
    }
    return defaults;
}

}

FolderSettings::FolderSettings(KSharedConfig::Ptr config)
    : m_config(std::move(config))
{
}

QString FolderSettings::lockPath() const
{
    const QDir directory(QStandardPaths::writableLocation(m_config->locationType()));
    return directory.filePath(m_config->name()) + QStringLiteral(".thispc-folders.lock");
}

bool FolderSettings::isFolderGroup(const QString &name)
{
    return name == hiddenFoldersGroup || name == addedFoldersGroup || name == personalFoldersGroup;
}

QList<FolderSettings::Folder> FolderSettings::visibleFolders() const
{
    const auto hidden = m_config->group(hiddenFoldersGroup);
    const auto overrides = m_config->group(personalFoldersGroup);
    QList<Folder> folders;
    QSet<QString> standardPaths{QDir::cleanPath(QDir::homePath())};
    QSet<QString> visiblePaths;
    for (const auto &folder : personalFolders()) {
        const auto saved = overrides.readEntry(folder.key, QStringList{});
        const auto values = personalFolderValues(folder.defaults(), saved);
        const QString &path = values[0];
        const bool usesDefaultPath = saved.value(0).isEmpty();
        if (!QDir::isAbsolutePath(path) || visiblePaths.contains(path)
            || (usesDefaultPath && (standardPaths.contains(path) || !QFileInfo(path).isDir()))) {
            continue;
        }
        if (usesDefaultPath) {
            standardPaths.insert(path);
        }
        if (!hidden.readEntry(folder.key, false)) {
            folders.append({QString::fromLatin1(folder.key), path, values[1], saved.value(2), QString::fromLatin1(folder.icon)});
            visiblePaths.insert(path);
        }
    }
    const auto added = m_config->group(addedFoldersGroup);
    for (const auto &key : added.keyList()) {
        const auto values = added.readEntry(key, QStringList{});
        if (values.size() != 3 || hidden.readEntry(key, false) || !QDir::isAbsolutePath(values[0]) || visiblePaths.contains(values[0])) {
            continue;
        }
        folders.append({key, values[0], values[1], values[2], {}});
        visiblePaths.insert(values[0]);
    }
    return folders;
}

std::optional<FolderSettings::Edit> FolderSettings::beginEdit(const QString &key) const
{
    if (key.isEmpty()) {
        return Edit{{{}, {}, {}, defaultIcon, {}}, {}, {}};
    }
    for (const auto &folder : personalFolders()) {
        if (key == QLatin1String(folder.key)) {
            const auto defaults = folder.defaults();
            const auto saved = m_config->group(personalFoldersGroup).readEntry(key, QStringList{});
            const auto values = personalFolderValues(defaults, saved);
            return Edit{{key, values[0], values[1], values[2], saved.value(2).isEmpty() ? defaults[2] : QString()}, saved, defaults};
        }
    }
    const auto saved = m_config->group(addedFoldersGroup).readEntry(key, QStringList{});
    if (saved.size() != 3) {
        return std::nullopt;
    }
    return Edit{{key, saved[0], saved[1], saved[2], {}}, saved, {}};
}

bool FolderSettings::isAdded(const QString &key) const
{
    return m_config->group(addedFoldersGroup).hasKey(key);
}

bool FolderSettings::canEdit(const QString &key) const
{
    return !m_config->group(isAdded(key) ? addedFoldersGroup : personalFoldersGroup).isEntryImmutable(key);
}

bool FolderSettings::canHide(const QString &key) const
{
    return !m_config->group(hiddenFoldersGroup).isEntryImmutable(key);
}

FolderSettings::Result FolderSettings::save(const Edit &edit, QUrl url, QString label, const QString &icon) const
{
    if (url.host() == QLatin1String("localhost")) {
        url.setHost({});
    }
    const QString path = QDir::cleanPath(url.toLocalFile());
    const QFileInfo folder(path);
    const QString &oldKey = edit.folder.key;
    const bool editing = !oldKey.isEmpty();
    const bool personal = !edit.defaults.isEmpty();
    const bool samePath = editing && path == edit.folder.path;
    const bool unavailableOriginal = samePath && !folder.exists();
    if (!url.isLocalFile() || !url.host().isEmpty() || !folder.isAbsolute() || (!folder.isDir() && !unavailableOriginal)) {
        return Result::InvalidPath;
    }

    const QString pathKey = QString::fromLatin1(QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha256).toHex());
    const QString key = personal ? oldKey : pathKey;
    const bool moving = editing && key != oldKey;
    const auto lockFile = lockPath();
    QLockFile lock(lockFile);
    if (!lockSettings(lock, lockFile)) {
        return Result::SaveFailed;
    }
    m_config->reparseConfiguration();
    const auto added = m_config->group(addedFoldersGroup);
    auto edited = m_config->group(personal ? personalFoldersGroup : addedFoldersGroup);
    auto hidden = m_config->group(hiddenFoldersGroup);
    if (editing) {
        const auto current = beginEdit(oldKey);
        if (!current || current->saved != edit.saved || current->folder.path != edit.folder.path
            || current->folder.name != edit.folder.name || current->folder.icon != edit.folder.icon || hidden.readEntry(oldKey, false)) {
            return Result::Changed;
        }
    }
    const auto visible = visibleFolders();
    const bool duplicate = std::any_of(visible.cbegin(), visible.cend(), [&](const Folder &item) {
        return item.path == path && item.key != oldKey;
    });
    if (duplicate || ((moving || (personal && !samePath)) && added.hasKey(pathKey))) {
        return Result::Duplicate;
    }

    label = label.trimmed();
    if (label.isEmpty()) {
        label = folder.fileName().isEmpty() ? path : folder.fileName();
    }
    const bool wasHidden = !personal && hidden.readEntry(key, false);
    if (edited.isEntryImmutable(key) || (moving && edited.isEntryImmutable(oldKey)) || (wasHidden && hidden.isEntryImmutable(key))) {
        return Result::SaveFailed;
    }

    const auto previous = edited.readEntry(key, QStringList{});
    QStringList values{path, label, icon};
    if (personal) {
        for (qsizetype i = 0; i < values.size(); ++i) {
            if (values[i] == edit.defaults[i]) {
                values[i].clear();
            }
        }
        if (std::all_of(values.cbegin(), values.cend(), [](const QString &value) { return value.isEmpty(); })) {
            values.clear();
        }
    }
    if (values.isEmpty()) {
        if (previous.isEmpty()) {
            return Result::Unchanged;
        }
        edited.deleteEntry(key, KConfig::Notify);
    } else {
        edited.writeEntry(key, values, KConfig::Notify);
    }
    if (moving) {
        edited.deleteEntry(oldKey, KConfig::Notify);
    }
    if (wasHidden) {
        hidden.deleteEntry(key, KConfig::Notify);
    }
    if (!m_config->sync()) {
        if (previous.isEmpty()) {
            edited.deleteEntry(key);
        } else {
            edited.writeEntry(key, previous);
        }
        if (moving) {
            edited.writeEntry(oldKey, edit.saved);
        }
        if (wasHidden) {
            hidden.writeEntry(key, true);
        }
        return Result::SaveFailed;
    }
    return Result::Saved;
}

FolderSettings::Result FolderSettings::hide(const QString &key) const
{
    const auto lockFile = lockPath();
    QLockFile lock(lockFile);
    if (!lockSettings(lock, lockFile)) {
        return Result::SaveFailed;
    }
    m_config->reparseConfiguration();
    auto hidden = m_config->group(hiddenFoldersGroup);
    if (!beginEdit(key) || hidden.readEntry(key, false) || hidden.isEntryImmutable(key)) {
        return Result::Unchanged;
    }
    hidden.writeEntry(key, true, KConfig::Notify);
    if (!hidden.sync()) {
        hidden.writeEntry(key, false);
        return Result::SaveFailed;
    }
    return Result::Saved;
}
