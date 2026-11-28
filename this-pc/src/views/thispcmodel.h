// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "thispcentries.h"

#include <QStandardItemModel>

namespace ThisPc
{
enum ItemRole {
    UrlRole = Qt::UserRole + 1,
    DeviceRole,
    StatusTextRole,
    UsageRole,
    LowSpaceRole,
    DriveLetterIdRole = Qt::UserRole + 7,
    DeviceActionsRole = Qt::UserRole + 10,
    KindRole,
    IdRole,
    BaseStatusRole,
    LocationTextRole,
};

enum Column { NameColumn, TotalColumn, AvailableColumn, UsageColumn, EncryptionColumn };
enum Section { Folders, Drives, Removable, Network };

class Model final : public QStandardItemModel
{
public:
    explicit Model(const QFont &sectionFont, QObject *parent = nullptr);

    QModelIndex section(Section section) const;
    void setEntries(Section section, const QList<Entry> &entries, const DriveLetters &letters);
    void setSortOrder(Qt::SortOrder order);
    void setSpace(const QModelIndex &index, quint64 total, quint64 available);

private:
    void sortSection(Section section);
    Qt::SortOrder m_order = Qt::AscendingOrder;
};

EntryKind entryKind(const QModelIndex &index);
}
