// SPDX-License-Identifier: GPL-2.0-or-later

#include "thispcmodel.h"

#include <KFormat>
#include <KLocalizedString>

#include <QFont>
#include <QHash>

#include <algorithm>

namespace ThisPc
{
namespace
{
using EntryKey = QPair<EntryKind, QString>;

class NameItem final : public QStandardItem
{
public:
    bool operator<(const QStandardItem &other) const override
    {
        return order < static_cast<const NameItem &>(other).order;
    }

    QString name;
    QChar letter;
    qsizetype sourceOrder = 0;
    qsizetype order = 0;
};
}

Model::Model(const QFont &sectionFont, QObject *parent)
    : QStandardItemModel(parent)
{
    setHorizontalHeaderLabels({i18nc("@title:column", "Name"),
                               i18nc("@title:column", "Capacity"),
                               i18nc("@title:column", "Free Space"),
                               i18nc("@title:column", "Used"),
                               i18nc("@title:column", "Encryption")});
    const QStringList titles{i18nc("@title:group personal folders", "Folders"),
                             i18nc("@title:group storage", "Devices and Drives"),
                             i18nc("@title:group removable storage and portable devices", "Removable Devices"),
                             i18nc("@title:group saved remote folders", "Network locations")};
    QFont font(sectionFont);
    font.setBold(true);
    for (const auto &title : titles) {
        auto *heading = new QStandardItem(title);
        heading->setFont(font);
        heading->setFlags(Qt::ItemIsEnabled);
        appendRow(heading);
    }
}

QModelIndex Model::section(Section section) const
{
    return index(section, NameColumn);
}

EntryKind entryKind(const QModelIndex &index)
{
    return EntryKind(index.data(KindRole).toInt());
}

void Model::setEntries(Section section, const QList<Entry> &entries, const DriveLetters &letters)
{
    auto *heading = item(section);
    QSet<EntryKey> desired;
    for (const auto &entry : entries) {
        desired.insert({entry.kind, entry.id});
    }
    QHash<EntryKey, NameItem *> existing;
    for (int row = heading->rowCount() - 1; row >= 0; --row) {
        auto *name = static_cast<NameItem *>(heading->child(row));
        const EntryKey key{EntryKind(name->data(KindRole).toInt()), name->data(IdRole).toString()};
        if (desired.contains(key)) {
            existing.insert(key, name);
        } else {
            heading->removeRow(row);
        }
    }

    for (qsizetype row = 0; row < entries.size(); ++row) {
        const auto &entry = entries[row];
        auto *name = existing.take({entry.kind, entry.id});
        if (!name) {
            name = new NameItem;
            heading->appendRow({name, new QStandardItem, new QStandardItem, new QStandardItem, new QStandardItem});
        }
        name->name = entry.name;
        name->letter = section == Folders ? QChar() : letters.letter(entry.driveLabel.id);
        name->sourceOrder = row;

        const auto displayName = letters.displayName(entry.name, entry.driveLabel);
        const QString encryption = entry.locked && entry.status.isEmpty() ? entry.encryption : QString();
        const QString status = encryption.isEmpty() ? entry.status : encryption;
        const auto index = name->index();
        // Capacity belongs to the current destination. Keep it through label, icon and sort changes.
        const bool clearSpace = name->data(UrlRole).toUrl() != entry.url || name->data(BaseStatusRole).toString() != status;
        name->setData(status, BaseStatusRole);
        if (clearSpace) {
            setSpace(index, 0, 0);
        }
        if (!name->data(UsageRole).isValid()) {
            name->setData(status, StatusTextRole);
            heading->child(name->row(), AvailableColumn)->setText(entry.status);
        }

        QStringList locations;
        if (!entry.networkSource.isEmpty()) {
            for (const auto &source : entry.networkSource.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
                locations.append(QUrl(source).toDisplayString(QUrl::RemovePassword | QUrl::PreferLocalFile));
            }
        }
        const auto destination = entry.url.toDisplayString(QUrl::RemovePassword | QUrl::PreferLocalFile);
        if (!destination.isEmpty() && !locations.contains(destination)) {
            locations.append(destination);
        }
        if (locations.isEmpty() && !entry.driveLabel.devicePath.isEmpty()) {
            locations.append(entry.driveLabel.devicePath);
        }
        setItemData(index, {{Qt::DisplayRole, displayName},
                            {LocationTextRole, locations.join(QStringLiteral(" · "))},
                            {KindRole, int(entry.kind)},
                            {IdRole, entry.id},
                            {UrlRole, entry.url},
                            {DriveLetterIdRole, entry.driveLabel.id},
                            {DeviceRole, QVariant::fromValue(entry.device)},
                            {DeviceActionsRole, QVariant::fromValue(entry.deviceActions)}});
        if (name->icon().cacheKey() != entry.icon.cacheKey()) {
            name->setIcon(entry.icon);
        }
        heading->child(name->row(), EncryptionColumn)->setText(encryption);

        QStringList tooltip{displayName};
        if (!entry.networkSource.isEmpty()) {
            tooltip.append(entry.networkSource);
        }
        if (entry.url.isLocalFile()) {
            tooltip.append(entry.url.toLocalFile());
        }
        if (!entry.driveLabel.devicePath.isEmpty()) {
            tooltip.append(entry.driveLabel.devicePath);
        }
        if (!entry.encryption.isEmpty()) {
            tooltip.append(entry.encryption);
        }
        const QString richTooltip = QStringLiteral("<qt>%1</qt>").arg(tooltip.join(QLatin1Char('\n')).toHtmlEscaped()
                                                                         .replace(QLatin1Char('\n'), QStringLiteral("<br>")));
        if (entry.networkSource.isEmpty()) {
            name->setToolTip(richTooltip);
        } else {
            for (int column = NameColumn; column <= EncryptionColumn; ++column) {
                heading->child(name->row(), column)->setToolTip(richTooltip);
            }
        }
    }
    sortSection(section);
}

void Model::setSortOrder(Qt::SortOrder order)
{
    if (m_order == order) {
        return;
    }
    m_order = order;
    for (const auto section : {Folders, Drives, Removable, Network}) {
        sortSection(section);
    }
}

void Model::sortSection(Section section)
{
    auto *heading = item(section);
    QList<NameItem *> names;
    names.reserve(heading->rowCount());
    for (int row = 0; row < heading->rowCount(); ++row) {
        names.append(static_cast<NameItem *>(heading->child(row)));
    }
    std::sort(names.begin(), names.end(), [this](const NameItem *a, const NameItem *b) {
        if (a->letter != b->letter) {
            return !a->letter.isNull() && (b->letter.isNull() || a->letter < b->letter);
        }
        const int compare = QString::localeAwareCompare(a->name, b->name);
        if (compare == 0) {
            return a->sourceOrder < b->sourceOrder;
        }
        return m_order == Qt::AscendingOrder ? compare < 0 : compare > 0;
    });
    bool reorder = false;
    for (qsizetype row = 0; row < names.size(); ++row) {
        auto *name = names[row];
        name->order = row;
        reorder |= name->row() != row;
    }
    if (reorder) {
        heading->sortChildren(NameColumn);
    }
}

void Model::setSpace(const QModelIndex &index, quint64 total, quint64 available)
{
    const QModelIndex usageIndex = index.siblingAtColumn(UsageColumn);
    if (total == 0) {
        if (index.data(UsageRole).isValid()) {
            setItemData(index, {{StatusTextRole, index.data(BaseStatusRole)}, {UsageRole, {}}, {LowSpaceRole, {}}});
            setData(index.siblingAtColumn(TotalColumn), {});
            setData(index.siblingAtColumn(AvailableColumn), index.data(BaseStatusRole));
            setItemData(usageIndex, {{UsageRole, {}}, {LowSpaceRole, {}}, {Qt::AccessibleTextRole, {}}});
        }
        return;
    }

    const quint64 free = std::min(available, total);
    const double usedFraction = double(total - free) / double(total);
    // Compare free * 10 < total without overflowing the byte counts.
    const bool lowSpace = free <= (total - 1) / 10;
    const QString totalText = KFormat().formatByteSize(total);
    const QString freeText = KFormat().formatByteSize(free);
    setItemData(index,
                {{StatusTextRole, i18nc("@info:status free disk space and total capacity", "%1 free of %2", freeText, totalText)},
                 {UsageRole, usedFraction},
                 {LowSpaceRole, lowSpace}});
    setData(index.siblingAtColumn(TotalColumn), totalText);
    setData(index.siblingAtColumn(AvailableColumn), freeText);
    setItemData(usageIndex,
                {{UsageRole, usedFraction},
                 {LowSpaceRole, lowSpace},
                 {Qt::AccessibleTextRole, i18nc("@info:status percent of disk space used", "%1% used", qRound(100.0 * usedFraction))}});
}

}
