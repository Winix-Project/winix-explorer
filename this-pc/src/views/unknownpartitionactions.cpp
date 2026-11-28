// SPDX-License-Identifier: GPL-2.0-or-later

#include "unknownpartitionactions.h"
#include "plugins/thispcappearance.h"
#include "driveletterdialog.h"
#include "storage/registeredvolumes.h"
#include "plugins/contextmenuplugin.h"

#include <KFormat>
#include <KIO/CommandLauncherJob>
#include <KIO/JobUiDelegateFactory>
#include <KLocalizedString>
#include <KService>

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusReply>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QStandardPaths>
#include <QVBoxLayout>

namespace
{
const QString service = QStringLiteral("org.freedesktop.UDisks2");
const QString blockInterface = service + QStringLiteral(".Block");

QVariantMap properties(const QString &path, const QString &interface)
{
    auto message = QDBusMessage::createMethodCall(service, path, QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("GetAll"));
    message << interface;
    const QDBusReply<QVariantMap> reply = QDBusConnection::systemBus().call(message, QDBus::Block, 2000);
    return reply.isValid() ? reply.value() : QVariantMap();
}

struct Partition
{
    QString source;
    QString udi;
    QString device;
    QString disk;
    QString drive;
    QString uuid;
    QString table;
    uint number = 0;
    qulonglong size = 0;
    bool canPowerOff = false;
};

Partition partition(const QString &source)
{
    // Re-discover by the stable source, never by a cached /dev/sdX name. This
    // also rejects partitions that disappeared or acquired a filesystem.
    for (const auto &candidate : RegisteredVolumes::instance().availableDevices(true)) {
        if (candidate.source != source) {
            continue;
        }
        if (candidate.busy) {
            return {};
        }
        const auto udi = candidate.sourceDevice.udi();
        const auto block = properties(udi, blockInterface);
        const auto part = properties(udi, service + QStringLiteral(".Partition"));
        const QString tablePath = part.value(QStringLiteral("Table")).value<QDBusObjectPath>().path();
        const QString drivePath = block.value(QStringLiteral("Drive")).value<QDBusObjectPath>().path();
        if (tablePath.isEmpty() || tablePath == QLatin1String("/") || drivePath.isEmpty() || drivePath == QLatin1String("/")) {
            return {};
        }
        const auto disk = properties(tablePath, blockInterface);
        const auto drive = properties(drivePath, service + QStringLiteral(".Drive"));
        const QString device = QFile::decodeName(block.value(QStringLiteral("Device")).toByteArray().split('\0').value(0));
        const QString diskDevice = QFile::decodeName(disk.value(QStringLiteral("Device")).toByteArray().split('\0').value(0));
        const auto canonical = QFileInfo(source).canonicalFilePath();
        if (device.isEmpty() || diskDevice.isEmpty() || canonical.isEmpty() || canonical != QFileInfo(device).canonicalFilePath()
            || part.value(QStringLiteral("Number")).toUInt() == 0 || block.value(QStringLiteral("Size")).toULongLong() == 0
            || !block.value(QStringLiteral("IdUsage")).toString().isEmpty() || !block.value(QStringLiteral("IdType")).toString().isEmpty()) {
            return {};
        }
        const auto table = properties(tablePath, service + QStringLiteral(".PartitionTable"));
        return {source, udi, device, diskDevice, drivePath, part.value(QStringLiteral("UUID")).toString(),
                table.value(QStringLiteral("Type")).toString(), part.value(QStringLiteral("Number")).toUInt(),
                block.value(QStringLiteral("Size")).toULongLong(), drive.value(QStringLiteral("CanPowerOff")).toBool()};
    }
    return {};
}

bool stillCurrent(const Partition &expected)
{
    const auto current = partition(expected.source);
    return !current.udi.isEmpty() && current.udi == expected.udi && current.device == expected.device
        && current.disk == expected.disk && current.drive == expected.drive && current.uuid == expected.uuid && current.size == expected.size;
}

void showProperties(QWidget &parent, const Partition &info)
{
    auto *dialog = new QDialog(&parent);
    dialog->setObjectName(QStringLiteral("thisPcPartitionProperties"));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(i18nc("@title:window", "Partition Properties"));
    auto *layout = new QVBoxLayout(dialog);
    auto *form = new QFormLayout;
    const auto add = [&](const QString &name, const QString &value) {
        auto *label = new QLabel(value, dialog);
        label->setTextFormat(Qt::PlainText);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
        form->addRow(name, label);
    };
    add(i18nc("@label", "Device:"), info.device);
    add(i18nc("@label", "Disk:"), info.disk);
    add(i18nc("@label", "Capacity:"), i18nc("@info partition size", "%1 (%2 bytes)",
        KFormat().formatByteSize(info.size), QLocale().toString(info.size)));
    add(i18nc("@label", "Partition number:"), QString::number(info.number));
    if (!info.uuid.isEmpty()) add(i18nc("@label", "Partition UUID:"), info.uuid);
    if (!info.table.isEmpty()) add(i18nc("@label", "Partition table:"), info.table.toUpper());
    add(i18nc("@label", "File system:"), i18nc("@info:status storage device", "Unknown partition"));
    layout->addLayout(form);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    layout->addWidget(buttons);
    dialog->show();
}
}

void ThisPc::addUnknownPartitionActions(QMenu &menu, QWidget &parent, const QString &source, const QString &letterId,
                                       const std::function<void(const QString &)> &reportError)
{
    const auto info = partition(source);
    if (info.udi.isEmpty()) {
        return;
    }
    const auto validate = [info, reportError] {
        if (!stillCurrent(info)) {
            reportError(i18nc("@info", "The partition is no longer available. Refresh %1 and try again.", WinixExplorer::ThisPcAppearance::name()));
            return false;
        }
        return true;
    };
    menu.addSeparator();
    const auto executable = QStandardPaths::findExecutable(QStringLiteral("partitionmanager"));
    if (!executable.isEmpty() && KService::serviceByDesktopName(QStringLiteral("org.kde.partitionmanager"))) {
        auto *manage = menu.addAction(i18nc("@action:inmenu", "Manage with KDE Partition Manager…"), &parent, [&parent, info, validate, executable] {
            if (!validate()) return;
            auto *job = new KIO::CommandLauncherJob(executable, {QStringLiteral("--device"), info.disk}, &parent);
            job->setDesktopName(QStringLiteral("org.kde.partitionmanager"));
            job->setUiDelegate(KIO::createDefaultJobUiDelegate(KJobUiDelegate::AutoHandlingEnabled, &parent));
            job->start();
        });
        WinixExplorer::ContextMenu::mark(manage, "partition");
    }
    DriveLetterDialog::addAction(menu, parent, letterId, reportError);
    if (info.canPowerOff) {
        auto *remove = menu.addAction(i18nc("@action:inmenu", "Safely Remove"), &parent, [&parent, info, validate, reportError] {
            if (!validate()) return;
            // PowerOff operates on the actual parent drive. UDisks refuses busy
            // devices; never force an unmount or apply an operation to a partition path.
            auto request = QDBusMessage::createMethodCall(service, info.drive, service + QStringLiteral(".Drive"), QStringLiteral("PowerOff"));
            request << QVariantMap();
            parent.setProperty("thisPcSafeRemovalPending", true);
            auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(request), &parent);
            QObject::connect(watcher, &QDBusPendingCallWatcher::finished, &parent, [&parent, watcher, reportError] {
                const QDBusPendingReply<> reply = *watcher;
                parent.setProperty("thisPcSafeRemovalPending", false);
                watcher->deleteLater();
                if (reply.isError()) reportError(i18nc("@info", "Could not safely remove the drive: %1", reply.error().message()));
            });
        });
        remove->setEnabled(!parent.property("thisPcSafeRemovalPending").toBool());
        WinixExplorer::ContextMenu::mark(remove, "safely remove");
    }
    menu.addSeparator();
    auto *properties = menu.addAction(i18nc("@action:inmenu File", "Properties"), &parent, [&parent, info, validate] {
        if (validate()) showProperties(parent, info);
    });
    WinixExplorer::ContextMenu::mark(properties, "properties");
}
