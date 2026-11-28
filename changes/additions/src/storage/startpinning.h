// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "plugins/contextmenuplugin.h"

#include <KConfigGroup>
#include <KDesktopFile>
#include <KIO/DesktopExecParser>
#include <KLocalizedString>
#include <KMessageBox>
#include <KService>

#include <QBuffer>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QMenu>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>

// Shared native favorites implementation. Retain existing launcher IDs and paths.
namespace WinixExplorer::StartPinning
{
inline QString drivePinId(const QUrl &url)
{
    return QString::fromLatin1(QCryptographicHash::hash(url.toEncoded(), QCryptographicHash::Sha256).toHex());
}

inline QString saveDriveIcon(const QUrl &url, const QIcon &icon)
{
    const QString directory = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
        + QStringLiteral("/winixexplorer/pinned-drives");
    if (!QDir().mkpath(directory)) {
        return {};
    }
    const auto image = icon.pixmap(128, 128).toImage();
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    if (image.isNull() || !image.save(&buffer, "PNG")) {
        return {};
    }
    const auto content = QString::fromLatin1(QCryptographicHash::hash(png, QCryptographicHash::Sha256).toHex());
    const QString path = directory + QLatin1Char('/') + drivePinId(url) + QLatin1Char('-') + content + QStringLiteral(".png");
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(png) != png.size() || !file.commit()) {
        return {};
    }
    return path;
}

inline QString desktopExecArgument(QString value)
{
    // Desktop Exec argument quoting; KConfig supplies the desktop-file escaping layer.
    value.replace(QLatin1Char('%'), QStringLiteral("%%"));
    value.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    for (const QChar character : {QLatin1Char('"'), QLatin1Char('`'), QLatin1Char('$')}) {
        value.replace(character, QString(QLatin1Char('\\')) + character);
    }
    return QLatin1Char('"') + value + QLatin1Char('"');
}

inline QString saveDriveLauncher(const QUrl &url, const QString &label, const QString &icon)
{
    const QString directory = qEnvironmentVariable("WINIXEXPLORER_DESKTOP_DATA_HOME",
                                                    QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)) + QStringLiteral("/applications");
    if (!QDir().mkpath(directory)) {
        return {};
    }
    const QString path = directory + QStringLiteral("/org.winix.drive-") + drivePinId(url) + QStringLiteral(".desktop");
    KDesktopFile launcher(path);
    auto group = launcher.desktopGroup();
    group.writeEntry("Type", "Application");
    group.writeEntry("Name", label);
    group.writeEntry("Icon", icon);
    // Preserve the installed app's launch command (including the development profile launcher).
    QStringList arguments;
    if (const auto application = KService::serviceByDesktopName(QGuiApplication::desktopFileName()); application && application->isValid()) {
        KIO::DesktopExecParser parser(*application, {url});
        arguments = parser.resultingArguments();
    }
    if (arguments.isEmpty()) {
        arguments = {QCoreApplication::applicationFilePath(), url.toString(QUrl::FullyEncoded)};
    }
    for (auto &argument : arguments) {
        argument = desktopExecArgument(argument);
    }
    group.writeEntry("Exec", arguments.join(QLatin1Char(' ')));
    group.writeEntry("NoDisplay", true);
    group.writeEntry("Terminal", false);
    return launcher.sync() ? path : QString();
}


inline QAction *addStartAction(QMenu &menu, QWidget &parent, const QUrl &url, const QString &label, const QIcon &icon, bool drive)
{
    if (url.isEmpty() || !url.isValid() || url.isRelative()) {
        return nullptr;
    }
    const auto target = url.adjusted(QUrl::RemovePassword);
    const auto bus = QDBusConnection::sessionBus();
    auto *busInterface = bus.interface();
    if (!busInterface
        || !busInterface->isServiceRegistered(QStringLiteral("org.kde.plasmashell")).value()
        || !busInterface->isServiceRegistered(QStringLiteral("org.kde.ActivityManager")).value()) {
        return nullptr;
    }

    auto *pin = menu.addAction(i18nc("@action:inmenu", "Pin to Start"), &parent, [&parent, bus, target, label, icon, drive] {
        QString resource = target.toString();
        QString expectedIcon;
        if (drive) {
            const QString iconName = saveDriveIcon(target, icon);
            expectedIcon = iconName;
            resource = iconName.isEmpty() ? QString() : saveDriveLauncher(target, label, iconName);
            if (resource.isEmpty()) {
                KMessageBox::error(&parent, i18nc("@info", "Could not pin this location to Start."));
                return;
            }
        }
        const auto link = [&parent, bus, target, drive](const QString &resource) {
            auto request = QDBusMessage::createMethodCall(QStringLiteral("org.kde.ActivityManager"),
                                                          QStringLiteral("/ActivityManager/Resources/Linking"),
                                                          QStringLiteral("org.kde.ActivityManager.ResourcesLinking"),
                                                          QStringLiteral("LinkResourceToActivity"));
            request << (drive ? QStringLiteral("org.kde.plasma.favorites.applications") : QStringLiteral("org.kde.plasma.favorites.documents"))
                    << resource << QStringLiteral(":current");
            auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(request), &parent);
            QObject::connect(watcher, &QDBusPendingCallWatcher::finished, &parent, [&parent, watcher, bus, target, drive] {
                const QDBusPendingReply<> reply = *watcher;
                watcher->deleteLater();
                if (reply.isError()) {
                    KMessageBox::error(&parent, drive ? i18nc("@info", "Could not pin this location to Start.")
                                                    : i18nc("@info", "Could not pin the folder to Start."));
                } else if (drive) {
                    // Replace the older path-only favorite after the named launcher was linked successfully.
                    auto remove = QDBusMessage::createMethodCall(QStringLiteral("org.kde.ActivityManager"),
                                                                QStringLiteral("/ActivityManager/Resources/Linking"),
                                                                QStringLiteral("org.kde.ActivityManager.ResourcesLinking"),
                                                                QStringLiteral("UnlinkResourceFromActivity"));
                    remove << QStringLiteral("org.kde.plasma.favorites.documents") << target.toString() << QStringLiteral(":current");
                    bus.asyncCall(remove);
                }
            });
        };
        if (!drive) {
            link(resource);
            return;
        }
        // Use the same normalized ID as native favorites, including their Remove action.
        resource = QStringLiteral("applications:") + QFileInfo(resource).fileName();
        auto *rebuild = new QProcess(&parent);
        auto environment = QProcessEnvironment::systemEnvironment();
        for (const auto *name : {"DATA", "CONFIG", "CACHE"}) {
            const QString desktop = environment.value(QStringLiteral("WINIXEXPLORER_DESKTOP_%1_HOME").arg(QLatin1String(name)));
            if (!desktop.isEmpty()) {
                environment.insert(QStringLiteral("XDG_%1_HOME").arg(QLatin1String(name)), desktop);
            }
        }
        rebuild->setProcessEnvironment(environment);
        QObject::connect(rebuild, &QProcess::finished, &parent, [&parent, rebuild, link, resource, label, expectedIcon](int code, QProcess::ExitStatus status) {
            rebuild->deleteLater();
            if (status != QProcess::NormalExit || code != 0) {
                KMessageBox::error(&parent, i18nc("@info", "Could not pin this location to Start."));
                return;
            }
            // Cache-change notifications are asynchronous. Link only after the new entry is discoverable.
            auto *ready = new QTimer(&parent);
            QObject::connect(ready, &QTimer::timeout, &parent, [&parent, ready, link, resource, label, expectedIcon, attempts = 0]() mutable {
                const auto service = KService::serviceByStorageId(resource.mid(13));
                if (service && service->isValid() && service->name() == label && service->icon() == expectedIcon) {
                    ready->stop();
                    ready->deleteLater();
                    link(resource);
                } else if (++attempts == 100) {
                    ready->stop();
                    ready->deleteLater();
                    KMessageBox::error(&parent, i18nc("@info", "Could not pin this location to Start."));
                }
            });
            ready->start(50);
        });
        QObject::connect(rebuild, &QProcess::errorOccurred, &parent, [&parent, rebuild](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) {
                rebuild->deleteLater();
                KMessageBox::error(&parent, i18nc("@info", "Could not pin this location to Start."));
            }
        });
        rebuild->start(QStandardPaths::findExecutable(QStringLiteral("kbuildsycoca6")), {QStringLiteral("--noincremental")});
    });
    WinixExplorer::ContextMenu::mark(pin, "start");
    return pin;
}
}
