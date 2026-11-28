// SPDX-License-Identifier: GPL-2.0-or-later
#include "networklocationactions.h"
#include "plugins/thispcappearance.h"
#include "thispcmenuactions.h"
#include "storage/networklocations.h"
#include "storage/networkmounts.h"
#include "plugins/contextmenuplugin.h"

#include <KLocalizedString>
#include <KMessageBox>
#include <KPropertiesDialog>

#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QPointer>
#include <QScopeGuard>
#include <QVBoxLayout>

namespace
{
void editLocation(QWidget &parent, const QString &id)
{
    auto &network = NetworkLocations::instance();
    const auto location = network.location(id);
    if (location.id.isEmpty() || !network.canDisconnectShortcut(id)) {
        return;
    }
    const QPointer<QDialog> dialog(new QDialog(&parent));
    const auto cleanup = qScopeGuard([dialog] { delete dialog.data(); });
    dialog->setObjectName(QStringLiteral("editNetworkLocation"));
    dialog->setWindowTitle(i18nc("@title:window", "Edit Network Shortcut"));
    auto *layout = new QVBoxLayout(dialog.data());
    auto *form = new QFormLayout;
    layout->addLayout(form);
    auto *name = new QLineEdit(location.name, dialog.data());
    name->setObjectName(QStringLiteral("networkLocationName"));
    auto *address = new QLineEdit(dialog.data());
    address->setObjectName(QStringLiteral("networkLocationAddress"));
    const auto visibleUrl = location.url.adjusted(QUrl::RemovePassword);
    address->setText(visibleUrl.toString(QUrl::FullyEncoded));
    address->setLayoutDirection(Qt::LeftToRight);
    address->setPlaceholderText(QStringLiteral("smb://server/share"));
    form->addRow(i18nc("@label:textbox", "Name:"), name);
    form->addRow(i18nc("@label:textbox", "Address:"), address);
    auto *error = new QLabel(dialog.data());
    error->setObjectName(QStringLiteral("networkLocationError"));
    error->setWordWrap(true);
    error->setVisible(false);
    layout->addWidget(error);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, dialog.data());
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog.data(), &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, dialog.data(), [&] {
        auto url = QUrl(address->text().trimmed());
        // A name-only edit must not discard credentials already stored by KNetAttach.
        if (url == visibleUrl) {
            url = location.url;
        }
        const auto message = network.updateShortcut(id, name->text(), url);
        if (message.isEmpty()) {
            dialog->accept();
        } else {
            error->setText(message);
            error->setVisible(true);
        }
    });
    dialog->resize(520, dialog->sizeHint().height());
    dialog->exec();
}

void showProperties(QWidget &parent, const QString &id)
{
    const auto location = NetworkLocations::instance().location(id);
    if (location.id.isEmpty()) {
        return;
    }
    const QPointer<QDialog> dialog(new QDialog(&parent));
    const auto cleanup = qScopeGuard([dialog] { delete dialog.data(); });
    dialog->setObjectName(QStringLiteral("networkLocationProperties"));
    dialog->setWindowTitle(i18nc("@title:window", "%1 — Properties", location.name));
    auto *layout = new QVBoxLayout(dialog.data());
    auto *form = new QFormLayout;
    layout->addLayout(form);
    const auto field = [&](const QString &key, const QString &value) {
        auto *edit = new QLineEdit(value, dialog.data());
        edit->setReadOnly(true);
        edit->setObjectName(key);
        if (key != QLatin1String("networkLocationName")) {
            edit->setLayoutDirection(Qt::LeftToRight);
        }
        return edit;
    };
    form->addRow(i18nc("@label", "Name:"), field(QStringLiteral("networkLocationName"), location.name));
    form->addRow(i18nc("@label", "Address:"), field(QStringLiteral("networkLocationAddress"), location.url.toDisplayString(QUrl::RemovePassword)));
    form->addRow(i18nc("@label", "Protocol:"), field(QStringLiteral("networkLocationProtocol"), location.url.scheme().toUpper()));
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog.data());
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog.data(), &QDialog::reject);
    layout->addWidget(buttons);
    dialog->resize(520, dialog->sizeHint().height());
    dialog->exec();
}

QString driveStatus(NetworkLocations::State state)
{
    switch (state) {
    case NetworkLocations::State::Mounted: return i18nc("@info:status network drive", "Mounted");
    case NetworkLocations::State::Unavailable: return i18nc("@info:status network drive", "Unavailable");
    case NetworkLocations::State::Occupied: return i18nc("@info:status network drive", "Mount point in use");
    case NetworkLocations::State::Connecting: return i18nc("@info:status network drive", "Connecting…");
    case NetworkLocations::State::Disconnecting: return i18nc("@info:status network drive", "Disconnecting…");
    case NetworkLocations::State::Reconnecting: return i18nc("@info:status network drive", "Reconnecting…");
    default: return i18nc("@info:status network drive", "Disconnected");
    }
}

QLineEdit *field(QFormLayout &form, const QString &label, const QString &key, const QString &value)
{
    auto *edit = new QLineEdit(value);
    edit->setReadOnly(true);
    edit->setObjectName(key);
    edit->setLayoutDirection(Qt::LeftToRight);
    form.addRow(label, edit);
    return edit;
}

void driveProperties(QWidget &parent, const QString &id)
{
    auto &network = NetworkLocations::instance();
    const auto drive = network.drive(id);
    if (drive.id.isEmpty()) {
        return;
    }
    const QPointer<QDialog> dialog(new QDialog(&parent));
    const auto cleanup = qScopeGuard([dialog] { delete dialog.data(); });
    dialog->setObjectName(QStringLiteral("networkDriveProperties"));
    dialog->setWindowTitle(i18nc("@title:window", "%1 — Properties", network.displayName(drive)));
    auto *layout = new QVBoxLayout(dialog.data());
    auto *form = new QFormLayout;
    layout->addLayout(form);
    field(*form, i18nc("@label", "Name:"), QStringLiteral("networkDriveName"), network.displayName(drive));
    field(*form, i18nc("@label", "Network address:"), QStringLiteral("networkDriveAddress"), NetworkMounts::address(drive).toDisplayString(QUrl::RemovePassword));
    field(*form, i18nc("@label", "Mount point:"), QStringLiteral("networkDrivePath"), drive.path);
    field(*form, i18nc("@label", "Filesystem:"), QStringLiteral("networkDriveType"), drive.type);
    auto *status = field(*form, i18nc("@label", "Status:"), QStringLiteral("networkDriveStatus"), driveStatus(network.state(drive)));
    QObject::connect(&network, &NetworkLocations::driveStateChanged, dialog.data(), [&] { status->setText(driveStatus(network.state(network.drive(id)))); });
    QObject::connect(&network, &NetworkLocations::mountsChanged, dialog.data(), [&] { status->setText(driveStatus(network.state(network.drive(id)))); });
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog.data());
    if (network.state(drive) == NetworkLocations::State::Mounted) {
        auto *files = buttons->addButton(i18nc("@action:button", "File Properties…"), QDialogButtonBox::ActionRole);
        QObject::connect(files, &QPushButton::clicked, dialog.data(), [dialog, id] {
            const auto &network = NetworkLocations::instance();
            const auto current = network.drive(id);
            if (network.state(current) == NetworkLocations::State::Mounted) {
                KPropertiesDialog::showDialog(QUrl::fromLocalFile(current.path), dialog.data());
            }
        });
    }
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog.data(), &QDialog::reject);
    layout->addWidget(buttons);
    dialog->resize(560, dialog->sizeHint().height());
    dialog->exec();
}

void editDrive(QWidget &parent, const QString &id)
{
    auto &network = NetworkLocations::instance();
    const auto drive = network.drive(id);
    if (!network.canEditDrive(drive)) {
        return;
    }
    const QPointer<QDialog> dialog(new QDialog(&parent));
    const auto cleanup = qScopeGuard([dialog] { delete dialog.data(); });
    dialog->setObjectName(QStringLiteral("editNetworkConnection"));
    dialog->setWindowTitle(i18nc("@title:window", "Edit Connection Settings"));
    auto *layout = new QVBoxLayout(dialog.data());
    auto *form = new QFormLayout;
    layout->addLayout(form);
    auto *address = field(*form, i18nc("@label", "Network address:"), QStringLiteral("networkDriveAddress"), NetworkMounts::address(drive).toString(QUrl::FullyEncoded));
    address->setReadOnly(false);
    field(*form, i18nc("@label", "Mount point:"), QStringLiteral("networkDrivePath"), drive.path);
    field(*form, i18nc("@label", "Filesystem:"), QStringLiteral("networkDriveType"), drive.type);
    auto *info = new QLabel(i18nc("@info", "Saving a changed address disconnects the current mount and keeps its mount options. Connect again after saving. Administrator authorization is required."), dialog.data());
    info->setTextFormat(Qt::PlainText);
    info->setWordWrap(true);
    layout->addWidget(info);
    auto *error = new QLabel(dialog.data());
    error->setObjectName(QStringLiteral("networkConnectionError"));
    error->setWordWrap(true);
    error->hide();
    layout->addWidget(error);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, dialog.data());
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog.data(), &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, dialog.data(), [&] {
        buttons->button(QDialogButtonBox::Save)->setEnabled(false);
        network.updateDrive(drive, QUrl(address->text().trimmed()), dialog.data(), [&](const QString &message) {
            if (message.isEmpty()) {
                dialog->accept();
            } else {
                error->setText(message);
                error->show();
                buttons->button(QDialogButtonBox::Save)->setEnabled(true);
            }
        });
    });
    layout->addWidget(buttons);
    dialog->resize(560, dialog->sizeHint().height());
    dialog->exec();
}

void editDriveName(QWidget &parent, const QString &id)
{
    auto &network = NetworkLocations::instance();
    const auto drive = network.drive(id);
    if (drive.id.isEmpty()) {
        return;
    }
    const QPointer<QDialog> dialog(new QDialog(&parent));
    const auto cleanup = qScopeGuard([dialog] { delete dialog.data(); });
    dialog->setObjectName(QStringLiteral("editNetworkDrive"));
    dialog->setWindowTitle(i18nc("@title:window", "Edit Network Drive"));
    auto *layout = new QVBoxLayout(dialog.data());
    auto *form = new QFormLayout;
    layout->addLayout(form);
    auto *name = field(*form, i18nc("@label", "Name:"), QStringLiteral("networkDriveName"), network.displayName(drive));
    name->setReadOnly(false);
    name->setLayoutDirection(parent.layoutDirection());
    field(*form, i18nc("@label", "Network address:"), QStringLiteral("networkDriveAddress"), NetworkMounts::address(drive).toDisplayString(QUrl::RemovePassword));
    field(*form, i18nc("@label", "Mount point:"), QStringLiteral("networkDrivePath"), drive.path);
    auto *info = new QLabel(i18nc("@info", "This changes the name displayed in %1. The server address and mount point are kept.", WinixExplorer::ThisPcAppearance::name()), dialog.data());
    info->setTextFormat(Qt::PlainText);
    info->setWordWrap(true);
    layout->addWidget(info);
    auto *error = new QLabel(dialog.data());
    error->setWordWrap(true);
    error->hide();
    layout->addWidget(error);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, dialog.data());
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog.data(), &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, dialog.data(), [&] {
        const auto message = network.renameDrive(id, name->text());
        if (message.isEmpty()) {
            dialog->accept();
        } else {
            error->setText(message);
            error->show();
        }
    });
    layout->addWidget(buttons);
    dialog->resize(560, dialog->sizeHint().height());
    dialog->exec();
}
}

QAction *ThisPc::addNetworkShortcutActions(QMenu &menu, QWidget &parent, KFilePlacesModel &places, const QString &id, const QIcon &icon)
{
    const auto location = NetworkLocations::instance().location(id);
    if (location.id.isEmpty()) {
        return nullptr;
    }
    auto *terminal = ThisPc::addOpenTerminalAction(menu, parent, location.url);
    menu.addSeparator();
    auto *copy = menu.addAction(i18nc("@action:inmenu", "Copy Network Address"), &parent, [id] {
        const auto current = NetworkLocations::instance().location(id);
        if (!current.id.isEmpty()) {
            QApplication::clipboard()->setText(current.url.toString(QUrl::FullyEncoded | QUrl::RemovePassword));
        }
    });
    WinixExplorer::ContextMenu::mark(copy, "copy address");
    auto *local = menu.addAction(i18nc("@action:inmenu", "Copy Local Path"), &parent, [&parent, id] {
        const auto current = NetworkLocations::instance().location(id);
        if (current.id.isEmpty()) {
            return;
        }
        ThisPc::resolveNetworkLocalPath(parent, current.url, [&parent](const QString &path, const QString &error) {
            if (error.isEmpty()) {
                QApplication::clipboard()->setText(path);
            } else {
                KMessageBox::error(&parent, i18nc("@info", "Could not obtain a local path for this network location. Check that you can open the share and sign in, then try again. %1", error));
            }
        });
    });
    local->setEnabled(terminal && terminal->isEnabled());
    if (!local->isEnabled()) {
        local->setToolTip(i18nc("@info:tooltip", "Obtaining a local path requires KIO Fuse."));
    }
    WinixExplorer::ContextMenu::mark(local, "copy local path");
    menu.addSeparator();
    ThisPc::addPinToPlacesAction(menu, parent, places, location.url.adjusted(QUrl::RemovePassword), location.name, icon);
    ThisPc::addPinToStartAction(menu, parent, location.url, location.name, icon);
    menu.addSeparator();
    auto *edit = menu.addAction(i18nc("@action:inmenu", "Edit Network Shortcut…"), &parent, [&parent, id] { editLocation(parent, id); });
    edit->setEnabled(NetworkLocations::instance().canDisconnectShortcut(id));
    WinixExplorer::ContextMenu::mark(edit, "edit network location");
    menu.addSeparator();
    auto *properties = menu.addAction(i18nc("@action:inmenu File", "Properties"), &parent, [&parent, id] { showProperties(parent, id); });
    WinixExplorer::ContextMenu::mark(properties, "properties");
    return properties;
}

QAction *ThisPc::addNetworkDriveActions(QMenu &menu, QWidget &parent, KFilePlacesModel &places, const QString &id, const QIcon &icon)
{
    auto &network = NetworkLocations::instance();
    const auto drive = network.drive(id);
    if (drive.id.isEmpty()) {
        return nullptr;
    }
    const auto mountedUrl = [&network, id] {
        const auto current = network.drive(id);
        return network.state(current) == NetworkLocations::State::Mounted ? QUrl::fromLocalFile(current.path) : QUrl();
    };
    ThisPc::addOpenTerminalAction(menu, parent, mountedUrl(), mountedUrl);
    const auto address = NetworkMounts::address(drive);
    menu.addSeparator();
    if (!address.isEmpty()) {
        auto *copy = menu.addAction(i18nc("@action:inmenu", "Copy Network Address"), &parent, [id] {
            const auto address = NetworkMounts::address(NetworkLocations::instance().drive(id));
            if (!address.isEmpty()) {
                QApplication::clipboard()->setText(address.toString(QUrl::FullyEncoded | QUrl::RemovePassword));
            }
        });
        WinixExplorer::ContextMenu::mark(copy, "copy address");
    }
    if (network.state(drive) == NetworkLocations::State::Mounted) {
        auto *copy = menu.addAction(i18nc("@action:inmenu", "Copy Local Path"), &parent, [mountedUrl] {
            const auto url = mountedUrl();
            if (!url.isEmpty()) {
                QApplication::clipboard()->setText(url.toLocalFile());
            }
        });
        WinixExplorer::ContextMenu::mark(copy, "copy local path");
    }
    if (!address.isEmpty()) {
        menu.addSeparator();
        // Bookmark the remote address so disconnecting never opens an empty mount-point directory.
        ThisPc::addPinToPlacesAction(menu, parent, places, address, network.displayName(drive), icon);
        ThisPc::addPinToStartAction(menu, parent, address, network.displayName(drive), icon);
    }
    menu.addSeparator();
    auto *editName = menu.addAction(i18nc("@action:inmenu", "Edit Network Drive…"), &parent, [&parent, id] { editDriveName(parent, id); });
    WinixExplorer::ContextMenu::mark(editName, "edit network drive");
    if (network.canEditDrive(drive)) {
        menu.addSeparator();
        auto *edit = menu.addAction(i18nc("@action:inmenu", "Edit Connection Settings…"), &parent, [&parent, id] { editDrive(parent, id); });
        WinixExplorer::ContextMenu::mark(edit, "edit connection settings");
    }
    menu.addSeparator();
    auto *properties = menu.addAction(i18nc("@action:inmenu File", "Properties"), &parent, [&parent, id] { driveProperties(parent, id); });
    WinixExplorer::ContextMenu::mark(properties, "properties");
    return properties;
}
