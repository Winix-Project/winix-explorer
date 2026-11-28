// SPDX-License-Identifier: GPL-2.0-or-later
#include "thispcview.h"
#include "thispcstorageactions.h"
#include "plugins/registeredvolumeurl.h"
#include <KPasswordDialog>
#include <KLocalizedString>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QPointer>
#include <QScopeGuard>
#include <Solid/Device>

void ThisPcView::openEncrypted(const QString &id, bool unknown, const QString &name, OpenTarget target)
{
    if (!m_storageActions->canOpenEncrypted(id, unknown)) {
        return;
    }
    const auto volume = unknown ? RegisteredVolumes::Volume{} : RegisteredVolumes::instance().volume(id);
    if (volume.unlocked) {
        m_storageActions->openEncrypted(id, unknown, {}, target);
        return;
    }

    const QPointer<ThisPcView> page(this);
    const QPointer<KPasswordDialog> dialog(new KPasswordDialog(this));
    const auto cleanup = qScopeGuard([dialog] { delete dialog.data(); });
    const auto prompt = i18nc("@info", "Enter the password to unlock %1.", unknown ? name : volume.name);
    dialog->setPrompt(QStringLiteral("<qt>%1</qt>").arg(prompt.toHtmlEscaped()));
    if (dialog->exec() != QDialog::Accepted || !page || !dialog || !isVisible()) {
        return;
    }
    auto password = dialog->password();
    dialog->setPassword({});
    m_storageActions->openEncrypted(id, unknown, password, target);
    password.fill(QChar());
}

void ThisPcView::openRegisteredVolumeLocation(const QUrl &location)
{
    if (m_openingRegisteredLocation) {
        return;
    }
    const auto id = WinixExplorer::RegisteredVolumeUrl::id(location);
    if (id.isEmpty()) {
        Q_EMIT errorMessage(i18nc("@info", "This encrypted-volume shortcut is invalid."));
        return;
    }
    // The bookmark is a launch target. Keep the dashboard as the location when
    // the password dialog is canceled so clicking the same pin retries normally.
    m_openingRegisteredLocation = true;
    const QPointer<ThisPcView> page(this);
    Q_EMIT openRequested(QUrl(QStringLiteral("thispc:/")), OpenTarget::CurrentTab);
    if (!page) {
        return;
    }
    QTimer::singleShot(0, this, [this, page, id] {
        const auto cleanup = qScopeGuard([page] { if (page) page->m_openingRegisteredLocation = false; });
        if (!isVisible()) {
            return;
        }
        const auto volume = RegisteredVolumes::instance().volume(id);
        if (volume.source.isEmpty()) {
            Q_EMIT errorMessage(i18nc("@info", "This encrypted volume is no longer registered."));
        } else if (!volume.sourceAvailable && !volume.unlocked) {
            Q_EMIT errorMessage(i18nc("@info", "The encrypted drive or container is not available."));
        } else {
            openEncrypted(id, false, volume.name, OpenTarget::CurrentTab);
        }
    });
}

QList<RegisteredVolumes::Candidate> ThisPcView::manualEncryptedDevices() const
{
    auto candidates = RegisteredVolumes::instance().availableDevices();
    candidates.removeIf([this](const RegisteredVolumes::Candidate &candidate) {
        return m_displayedStorageDevices.contains(candidate.sourceDevice.udi());
    });
    return candidates;
}

void ThisPcView::registerEncryptedVolume(bool device)
{
    const QPointer<ThisPcView> page(this);
    auto &volumes = RegisteredVolumes::instance();
    QString name;
    QString source;
    if (device) {
        const auto candidates = manualEncryptedDevices();
        if (candidates.isEmpty()) {
            Q_EMIT errorMessage(i18nc("@info", "There are no additional drives or partitions available to register."));
            return;
        }
        QStringList choices;
        for (const auto &candidate : candidates) {
            choices.append(candidate.name);
        }
        bool accepted;
        const QString selected = QInputDialog::getItem(this,
                                                        i18nc("@title:window", "Add Encrypted Drive"),
                                                        i18nc("@label:listbox", "Drive or partition:"),
                                                        choices, 0, false, &accepted);
        const auto selection = choices.indexOf(selected);
        if (!page || !accepted || selection < 0) {
            return;
        }
        const auto candidate = candidates.at(selection);
        name = candidate.name;
        source = candidate.source;
    } else {
        const QString path = QFileDialog::getOpenFileName(this, i18nc("@title:window", "Add Encrypted Container"));
        if (!page || path.isEmpty()) {
            return;
        }
        const QFileInfo file(path);
        source = file.canonicalFilePath();
        name = file.fileName();
    }
    if (!QFileInfo::exists(source)) {
        Q_EMIT errorMessage(i18nc("@info", "The selected drive or file is no longer available."));
        return;
    }
    const QStringList formats{QStringLiteral("VeraCrypt"), QStringLiteral("TrueCrypt")};
    bool accepted;
    const auto format = QInputDialog::getItem(this,
                                              i18nc("@title:window", "Encryption Type"),
                                              i18nc("@label:listbox", "Encrypted with:"),
                                              formats, source.endsWith(QLatin1String(".tc"), Qt::CaseInsensitive) ? 1 : 0, false, &accepted);
    if (page && accepted) {
        volumes.add(name, source, format.toLower());
    }
}

