// SPDX-License-Identifier: GPL-2.0-or-later

#include "encryptedvolumehelper.h"
#include "thispcconfig.h"
#include "privilegedhelper.h"
#include "tcryptrequest.h"

#include <KLocalizedString>

#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>

namespace EncryptedVolumeHelper
{
namespace
{
void run(QObject *owner, const QString &id, bool open, const QString &source, const QString &format, const QString &password, const Completion &done)
{
    QString helperPath;
#ifdef THISPC_CRYPT_HELPER
    helperPath = PrivilegedHelper::trustedExecutable(QString::fromLocal8Bit(THISPC_CRYPT_HELPER));
#endif
    const QString pkexec = QStandardPaths::findExecutable(QStringLiteral("pkexec"), {QStringLiteral("/usr/bin")});
    if (helperPath.isEmpty() || pkexec.isEmpty()) {
        done(i18nc("@info", "The Winix Explorer encrypted-volume helper or Polkit is missing. Install the system package to open registered volumes."), {});
        return;
    }

    QByteArray payload;
    if (open) {
        const QJsonObject request{{QStringLiteral("source"), source},
                                  {QStringLiteral("format"), format},
                                  {QStringLiteral("password"), password}};
        payload = QJsonDocument(request).toJson(QJsonDocument::Compact);
        payload.append('\n');
        if (payload.size() > TcryptRequest::maxSize) {
            payload.fill('\0');
            done(i18nc("@info", "The encrypted-volume request is too long."), {});
            return;
        }
    }

    auto *process = new QProcess(owner);
    QObject::connect(process, &QProcess::errorOccurred, owner, [process, done](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            process->deleteLater();
            done(i18nc("@info", "Could not start the Winix Explorer encrypted-volume helper."), {});
        }
    });
    const bool detect = open && format == QLatin1String("auto");
    QObject::connect(process, &QProcess::finished, owner, [process, open, detect, done](int status, QProcess::ExitStatus exitStatus) {
        process->deleteLater();
        if (exitStatus == QProcess::NormalExit && status == 0) {
            done({}, detect ? QString::fromLatin1(process->readAllStandardOutput()).trimmed() : QString());
        } else if (status == 126 || status == 127) {
            done(i18nc("@info", "Authorization was canceled or denied."), {});
        } else if (open && status == 4) {
            done(i18nc("@info", "The previous mapping is still in use. Close any programs using the disconnected device and try again."), {});
        } else if (detect && status == 1) {
            done(i18nc("@info", "Update the Winix Explorer encrypted-volume helper to open unknown partitions."), {});
        } else if (detect) {
            done(i18nc("@info", "Could not unlock the partition as VeraCrypt or TrueCrypt. Check the password and try again."), {});
        } else if (open) {
            done(status == 2 ? i18nc("@info", "Could not access the registered disk or file.")
                             : i18nc("@info", "Could not unlock the volume. Check the password and volume type."), {});
        } else {
            done(i18nc("@info", "Could not lock the volume. It may still be in use."), {});
        }
    });
    process->start(pkexec, {helperPath, open ? QStringLiteral("open") : QStringLiteral("close"), id});
    if (open) {
        process->write(payload);
        payload.fill('\0');
    }
    process->closeWriteChannel();
}
}

void open(QObject *owner, const QString &id, const QString &source, const QString &format, const QString &password, Completion done)
{
    run(owner, id, true, source, format, password, done);
}

void close(QObject *owner, const QString &id, Completion done)
{
    run(owner, id, false, {}, {}, {}, done);
}
}
