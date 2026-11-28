// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <KBookmark>
#include <KFilePlacesModel>

namespace WinixExplorer::PlacesGrouping
{
inline bool pinnedToPlaces(const KFilePlacesModel &model, const QModelIndex &index)
{
    return index.isValid() && !model.isDevice(index)
        && model.bookmarkForIndex(index).metaDataItem(QStringLiteral("WinixExplorerPinnedToPlaces")) == QLatin1String("true");
}

inline KFilePlacesModel::GroupType type(const KFilePlacesModel &model, const QModelIndex &index)
{
    return pinnedToPlaces(model, index) ? KFilePlacesModel::PlacesType : model.groupType(index);
}

inline bool groupHidden(const KFilePlacesModel &model, const QModelIndex &index)
{
    return index.isValid() && model.isGroupHidden(type(model, index));
}

inline bool hidden(const KFilePlacesModel &model, const QModelIndex &index)
{
    return index.data(KFilePlacesModel::HiddenRole).toBool() || groupHidden(model, index);
}

inline int hiddenCount(const KFilePlacesModel &model)
{
    int count = 0;
    for (int row = 0; row < model.rowCount(); ++row) {
        count += hidden(model, model.index(row, 0));
    }
    return count;
}

inline QModelIndexList indexes(const KFilePlacesModel &model, KFilePlacesModel::GroupType group)
{
    QModelIndexList result;
    for (int row = 0; row < model.rowCount(); ++row) {
        const auto index = model.index(row, 0);
        if (type(model, index) == group) {
            result.append(index);
        }
    }
    return result;
}

inline void setHidden(KFilePlacesModel &model, const QModelIndex &index, bool hide)
{
    if (!pinnedToPlaces(model, index)) {
        model.setPlaceHidden(index, hide);
        return;
    }
    auto bookmark = model.bookmarkForIndex(index);
    bookmark.setMetaDataItem(QStringLiteral("IsHidden"), hide ? QStringLiteral("true") : QStringLiteral("false"));
    model.refresh();
}

inline void pin(KFilePlacesModel &model, const QModelIndex &index)
{
    auto bookmark = model.bookmarkForIndex(index);
    if (bookmark.isNull() || model.isDevice(index)) {
        return;
    }
    bookmark.setMetaDataItem(QStringLiteral("WinixExplorerPinnedToPlaces"), QStringLiteral("true"));
    bookmark.setMetaDataItem(QStringLiteral("IsHidden"), QStringLiteral("false"));
    if (model.isGroupHidden(KFilePlacesModel::PlacesType)) {
        model.setGroupHidden(KFilePlacesModel::PlacesType, false);
    } else {
        model.refresh();
    }
}
}
