// SPDX-License-Identifier: GPL-2.0-or-later

#include "registeredvolumeproperties.h"

#include <KFormat>
#include <KIO/FileSystemFreeSpaceJob>
#include <KLocalizedString>

#include <QDialog>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QIcon>
#include <QLabel>
#include <QVBoxLayout>
#include <Solid/GenericInterface>

QDialog *ThisPc::showRegisteredVolumeProperties(QWidget &parent, const RegisteredVolumes::Volume &volume, const QString &name, const QIcon &icon)
{
    auto *dialog = new QDialog(&parent);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setObjectName(QStringLiteral("registeredVolumeProperties"));
    dialog->setWindowTitle(i18nc("@title:window", "Properties — %1", name));
    dialog->setWindowIcon(icon);
    auto *layout = new QVBoxLayout(dialog);
    auto *form = new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    layout->addLayout(form);
    const auto add = [form, dialog](const QString &title, const QString &value, const char *objectName) {
        auto *label = new QLabel(value, dialog);
        label->setObjectName(QString::fromLatin1(objectName));
        label->setTextFormat(Qt::PlainText);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
        label->setWordWrap(true);
        form->addRow(title, label);
        return label;
    };
    const auto unavailable = i18nc("@info:status", "Not available");
    add(i18nc("@label", "Name:"), name, "registeredVolumeName");
    const QString format = volume.format == QLatin1String("veracrypt") ? QStringLiteral("VeraCrypt")
        : volume.format == QLatin1String("truecrypt") ? QStringLiteral("TrueCrypt") : volume.format;
    add(i18nc("@label", "Encryption:"), format.isEmpty() ? unavailable : format, "registeredVolumeEncryption");
    const QString status = !volume.sourceAvailable ? i18nc("@info:status", "Disconnected")
        : !volume.unlocked ? i18nc("@info:status encrypted volume", "Locked")
        : volume.mountUrl.isLocalFile() ? i18nc("@info:status encrypted volume", "Unlocked and mounted")
                                      : i18nc("@info:status encrypted volume", "Unlocked, not mounted");
    add(i18nc("@label", "Status:"), status, "registeredVolumeStatus");
    const QFileInfo source(volume.source);
    const auto sourcePath = source.canonicalFilePath();
    add(i18nc("@label", "Device or container:"), sourcePath.isEmpty() ? volume.source : sourcePath, "registeredVolumeSource");
    quint64 bytes = 0;
    if (const auto *properties = volume.sourceDevice.as<Solid::GenericInterface>()) {
        bytes = properties->property(QStringLiteral("Size")).toULongLong();
    } else if (source.isFile()) {
        bytes = quint64(source.size());
    }
    auto *capacity = add(i18nc("@label", "Capacity:"), bytes ? KFormat().formatByteSize(bytes) : unavailable, "registeredVolumeCapacity");
    capacity->setProperty("bytes", QVariant::fromValue(bytes));
    if (volume.mountUrl.isLocalFile()) {
        add(i18nc("@label", "Mount point:"), volume.mountUrl.toLocalFile(), "registeredVolumeMountPoint");
        auto *used = add(i18nc("@label", "Used space:"), i18nc("@info:status", "Calculating…"), "registeredVolumeUsed");
        auto *free = add(i18nc("@label", "Available space:"), i18nc("@info:status", "Calculating…"), "registeredVolumeAvailable");
        auto *job = KIO::fileSystemFreeSpace(volume.mountUrl);
        job->setParent(dialog);
        job->setUiDelegate(nullptr);
        QObject::connect(job, &KJob::result, dialog, [job, used, free, unavailable] {
            if (job->error()) {
                used->setText(unavailable);
                free->setText(unavailable);
                return;
            }
            used->setText(KFormat().formatByteSize(job->size() - job->availableSize()));
            free->setText(KFormat().formatByteSize(job->availableSize()));
            used->setProperty("bytes", QVariant::fromValue(job->size() - job->availableSize()));
            free->setProperty("bytes", QVariant::fromValue(job->availableSize()));
        });
    }
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
    layout->addWidget(buttons);
    dialog->resize(560, dialog->sizeHint().height());
    dialog->show();
    return dialog;
}
