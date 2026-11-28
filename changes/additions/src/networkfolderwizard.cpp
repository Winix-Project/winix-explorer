// SPDX-License-Identifier: GPL-2.0-or-later

#include "networkfolderwizard.h"

#include <KIO/ApplicationLauncherJob>
#include <KNotificationJobUiDelegate>

KService::Ptr NetworkFolderWizard::service()
{
    return KService::serviceByDesktopName(QStringLiteral("org.kde.knetattach"));
}

void NetworkFolderWizard::launch(const KService::Ptr &service, QObject &parent)
{
    auto *job = new KIO::ApplicationLauncherJob(service, &parent);
    auto *delegate = new KNotificationJobUiDelegate;
    delegate->setAutoErrorHandlingEnabled(true);
    job->setUiDelegate(delegate);
    job->start();
}
