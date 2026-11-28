/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef PLACESDEVICEACTIONS_H
#define PLACESDEVICEACTIONS_H

#include <KFilePlacesModel>
#include <KLocalizedString>
#include <QAction>
#include <QIcon>
#include <QPersistentModelIndex>

struct PlacesDeviceActions {
    QAction *eject = nullptr;
    QAction *mount = nullptr;
    QAction *teardown = nullptr;
    QAction *partition = nullptr;
};

inline PlacesDeviceActions placesDeviceActions(KFilePlacesModel &places, const QPersistentModelIndex &index, QObject &owner)
{
    PlacesDeviceActions actions;
    if (!index.isValid() || !places.isDevice(index)) {
        return actions;
    }

    actions.eject = places.ejectActionForIndex(index);
    if (actions.eject) {
        actions.eject->setParent(&owner);
    }
    if (places.setupNeeded(index)) {
        actions.mount = new QAction(QIcon::fromTheme(QStringLiteral("media-mount")), i18ndc("kio6", "@action:inmenu", "Mount"), &owner);
    }
    actions.teardown = places.teardownActionForIndex(index);
    if (actions.teardown) {
        actions.teardown->setParent(&owner);
        if (!places.isTeardownAllowed(index)) {
            actions.teardown->setEnabled(false);
        }
    }
    if (auto *partition = places.partitionActionForIndex(index)) {
        // KIO's launcher captures the device. Check that it is still present when the menu action is used.
        actions.partition = new QAction(partition->icon(), partition->text(), &owner);
        partition->setParent(actions.partition);
        QObject::connect(actions.partition, &QAction::triggered, partition, [partition, index] {
            if (index.isValid()) {
                partition->trigger();
            }
        });
    }
    return actions;
}

#endif
