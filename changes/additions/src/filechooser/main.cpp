// SPDX-License-Identifier: GPL-2.0-or-later
#include "portal.h"
#include "plugins/applicationui.h"
#include "trash/recyclebintranslations.h"
#include <KIconTheme>
#include <KLocalizedString>
#include <QApplication>
#include <QDBusConnectionInterface>
#include <QDir>
#include <QTextStream>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (getuid() == 0) { QTextStream(stderr) << "Run the file chooser as your desktop user.\n"; return 1; }
    // Never route the provider's own widgets back through the portal.
    qunsetenv("GTK_USE_PORTAL");
    qputenv("QT_QPA_PLATFORMTHEME", "kde");
    QCoreApplication::setAttribute(Qt::AA_DisableSessionManager);
    KIconTheme::initTheme();
    WinixExplorer::RecycleBin::initializeTranslations();
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("winixexplorer"));
    app.setApplicationDisplayName(QStringLiteral("Winix Explorer"));
    app.setOrganizationDomain(QStringLiteral("winix.org"));
    app.setDesktopFileName(QStringLiteral("org.winix.Explorer"));
    app.setQuitOnLastWindowClosed(false);
    // KIO uses QEventLoopLocker. Its final job must not terminate this service
    // when a request closes while directory/preview work is still finishing.
    QCoreApplication::setQuitLockEnabled(false);
    KLocalizedString::setApplicationDomain("winixexplorer");
    QCoreApplication::addLibraryPath(QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(QStringLiteral("../lib/winixexplorer/plugins")));
    WinixExplorer::initializeApplicationUi(app);
    auto bus = QDBusConnection::sessionBus();
    WinixChooser::Portal portal(bus);
    if (!bus.isConnected() || !bus.registerObject(QStringLiteral("/org/freedesktop/portal/desktop"), &portal, QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllProperties)
        || !bus.registerService(QStringLiteral("org.freedesktop.impl.portal.desktop.winix"))) {
        QTextStream(stderr) << "Could not register the Winix file chooser service.\n"; return 1;
    }
    return app.exec();
}
