/*
    This file is part of the KDE project
    SPDX-FileCopyrightText: 2024 Felix Ernst <felixernst@kde.org>

    SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
*/

#include "winixexplorerpackageinstaller.h"

#include <KLocalizedString>

#if HAVE_PACKAGEKIT
#include "packagekit/transaction.h"
#else
#include <QDesktopServices>
#endif

#include <QTimer>
#include <QtAssert>
#include <memory>

WinixExplorerPackageInstaller::WinixExplorerPackageInstaller(const QString &packageName,
                                                 const QUrl &fallBackInstallationPageUrl,
                                                 std::function<bool()> isPackageInstalledCheck,
                                                 QObject *parent)
    : KJob(parent)
    , m_packageName{packageName}
    , m_fallBackInstallationPageUrl{fallBackInstallationPageUrl}
    , m_isPackageInstalledCheck{isPackageInstalledCheck}
{
}

void WinixExplorerPackageInstaller::start()
{
    if (m_isPackageInstalledCheck()) {
        emitResult();
        return;
    }

#if HAVE_PACKAGEKIT
    auto resolve = new WinixPackageKit::Transaction(this);
    auto packageId = std::make_shared<QString>();
    connect(resolve, &WinixPackageKit::Transaction::packageFound, this, [packageId](const QString &id) {
        if (packageId->isEmpty()) *packageId = id;
    });
    connect(resolve, &WinixPackageKit::Transaction::finished, this,
            [this, resolve, packageId](uint status, const QString &error, const QString &details) {
        resolve->deleteLater();
        if (status != WinixPackageKit::Success || !error.isEmpty()) {
            slotInstallationFailed(error, details);
        } else if (packageId->isEmpty()) {
            slotInstallationFailed(QStringLiteral("PackageNotFound"),
                                   i18nc("@info:shell about system packages", "Could not find package %1.", m_packageName));
        } else {
            install(*packageId);
        }
    });
    resolve->start(QStringLiteral("Resolve"), {QVariant::fromValue(WinixPackageKit::NoFilter), QStringList{m_packageName}});
#else
    QDesktopServices::openUrl(m_fallBackInstallationPageUrl);
    auto waitForSuccess = new QTimer(this);
    connect(waitForSuccess, &QTimer::timeout, this, [this]() {
        if (m_isPackageInstalledCheck()) {
            emitResult();
        }
    });
    waitForSuccess->start(3000);
#endif
}

#if HAVE_PACKAGEKIT
void WinixExplorerPackageInstaller::install(const QString &packageId)
{
    auto transaction = new WinixPackageKit::Transaction(this);
    connect(transaction, &WinixPackageKit::Transaction::progress, this, [this](uint percent, qulonglong speed) {
        if (percent <= 100) setPercent(percent);
        emitSpeed(speed);
    });
    connect(transaction, &WinixPackageKit::Transaction::finished, this,
            [this, transaction](uint status, const QString &error, const QString &details) {
        transaction->deleteLater();
        if (status == WinixPackageKit::Success && error.isEmpty()) {
            emitResult();
        } else {
            slotInstallationFailed(error.isEmpty() ? QString::number(status) : error, details);
        }
    });
    transaction->start(QStringLiteral("InstallPackages"), {QVariant::fromValue(WinixPackageKit::OnlyTrusted), QStringList{packageId}});
}

void WinixExplorerPackageInstaller::slotInstallationFailed(const QString &error, const QString &details)
{
    setErrorString(xi18nc("@info:shell %1 is package name, %2 is error message, %3 is error code",
                          "Installing <application>%1</application> failed: %2 (%3)<nl/>Please try installing <application>%1</application> manually instead.",
                          m_packageName, details, error));
    setError(KJob::UserDefinedError);
    emitResult();
}
#endif
