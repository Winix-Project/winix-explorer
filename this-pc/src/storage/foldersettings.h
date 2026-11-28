// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <KSharedConfig>
#include <QList>
#include <QStringList>
#include <QUrl>

#include <optional>

class FolderSettings
{
public:
    struct Folder {
        QString key;
        QString path;
        QString name;
        QString icon;
        QString builtInIcon;
    };

    struct Edit {
        Folder folder;
        QStringList saved;
        QStringList defaults;
    };

    enum class Result { Saved, Unchanged, InvalidPath, Duplicate, Changed, SaveFailed };

    explicit FolderSettings(KSharedConfig::Ptr config);

    QList<Folder> visibleFolders() const;
    std::optional<Edit> beginEdit(const QString &key) const;
    bool isAdded(const QString &key) const;
    bool canEdit(const QString &key) const;
    bool canHide(const QString &key) const;
    Result save(const Edit &edit, QUrl url, QString label, const QString &icon) const;
    Result hide(const QString &key) const;

    static bool isFolderGroup(const QString &name);
    static inline const auto defaultIcon = QStringLiteral("default-folder");

private:
    QString lockPath() const;
    KSharedConfig::Ptr m_config;
};
