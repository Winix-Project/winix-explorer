// SPDX-License-Identifier: GPL-2.0-or-later
#include "winixexplorercontextmenu.h"
#include "winixexplorermainwindow.h"
#include "winixexplorerviewcontainer.h"
#include "views/winixexplorerview.h"
#include "plugins/contextmenuhost.h"
#include <KApplicationTrader>
#include <KFileItemActions>
#include <KLocalizedString>
#include <KService>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTest>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("winixexplorer"));
    app.setDesktopFileName(QStringLiteral("org.winix.Explorer"));
    KLocalizedString::setApplicationDomain("winixexplorer");
    WinixExplorer::ContextMenu::install(app);
    const bool native = qEnvironmentVariableIsSet("WINIX_OPENWITH_NATIVE");
    if (native) {
        app.setProperty(WinixExplorer::ContextMenu::enabledProperty, false);
    }
    int failures = 0;
    const auto check = [&](bool condition, const QString &message) {
        qInfo().noquote() << (condition ? "PASS" : "FAIL") << message;
        failures += !condition;
    };
    check(native || app.property(WinixExplorer::ContextMenu::enabledProperty).toBool(), QStringLiteral("context plugin loaded"));
    QTemporaryDir directory;
    const auto fixture = [&](const QString &name, const QString &mime) {
        const auto path = directory.filePath(name);
        QFile f(path);
        f.open(QIODevice::WriteOnly);
        f.write("fixture\n");
        f.close();
        return KFileItem(QUrl::fromLocalFile(path), mime);
    };
    const auto file = fixture(QStringLiteral("File with spaces.txt"), QStringLiteral("text/plain"));
    const auto second = fixture(QStringLiteral("Other.txt"), QStringLiteral("text/plain"));
    const auto image = fixture(QStringLiteral("Image.png"), QStringLiteral("image/png"));
    QDir(directory.path()).mkdir(QStringLiteral("Folder"));
    const KFileItem folder(QUrl::fromLocalFile(directory.filePath(QStringLiteral("Folder"))));
    const auto scenario = qEnvironmentVariable("WINIX_OPENWITH_CASE");
    KFileItemList selection{file};
    if (scenario == QLatin1String("folder")) selection = {folder};
    if (scenario == QLatin1String("multiple")) selection = {file, second};
    if (scenario.startsWith(QLatin1String("mixed"))) selection = {file, image};
    if (scenario == QLatin1String("none")) {
        const auto unknown = fixture(QStringLiteral("Unknown.bin"), QStringLiteral("application/octet-stream"));
        QFile binary(unknown.localPath());
        binary.open(QIODevice::WriteOnly);
        binary.write(QByteArray(1024, '\0'));
        binary.close();
        selection = {KFileItem(unknown.url())};
    }
    WinixExplorerMainWindow window;
    const auto base = QUrl::fromLocalFile(directory.path());
    window.openDirectories({base}, false);
    window.show();
    QTest::qWait(200);
    KFileItemActions itemActions;
    itemActions.setParentWidget(&window);
    WinixExplorerContextMenu menu(&window, selection.first(), selection, base, &itemActions);
    menu.popup(window.mapToGlobal(QPoint(60, 60)));
    QTest::qWait(120);
    QMenu *submenu = nullptr;
    QAction *rootOpen = menu.defaultAction();
    const auto rootLabel = rootOpen ? rootOpen->text() : QString{};
    qInfo() << "root label while visible" << rootLabel << menu.isVisible();
    const auto shot = qEnvironmentVariable("WINIX_OPENWITH_SHOT");
    if (!shot.isEmpty()) menu.grab().save(shot + QStringLiteral(".root.png"));
    QAction *chooser = nullptr;
    for (auto *a : menu.actions()) {
        if (a->objectName() == QLatin1String("openWith_submenu")) submenu = a->menu();
        if ((a->objectName() == QLatin1String("openwith") || a->objectName() == QLatin1String("openwith_browse"))
            && !a->data().isValid()) chooser = a;
    }
    QJsonArray names;
    QStringList ids;
    QAction *firstApp = nullptr;
    if (submenu) {
        submenu->popup(menu.mapToGlobal(QPoint(menu.width(), 0)));
        QTest::qWait(100);
        for (auto *a : submenu->actions()) {
            if (const auto service = a->data().value<KService::Ptr>()) {
                if (!firstApp) firstApp = a;
                ids.append(service->storageId());
                names.append(a->text());
            }
            if (a->objectName() == QLatin1String("openwith_browse")) chooser = a;
        }
        if (!shot.isEmpty()) submenu->grab().save(shot);
    }
    qInfo().noquote() << "applications" << ids << QJsonDocument(names).toJson(QJsonDocument::Compact);
    check(chooser && chooser->isEnabled(), QStringLiteral("native application chooser available"));
    if (scenario == QLatin1String("none")) {
        check(!submenu && !firstApp, QStringLiteral("no invented application for an unassociated type"));
    } else if (native) {
        check(!ids.contains(QStringLiteral("qa-default.desktop")), QStringLiteral("disabled plugin retains native inline default"));
    } else {
        auto expected = scenario == QLatin1String("folder") ? QStringLiteral("org.winix.Explorer.desktop")
                                                           : QStringLiteral("qa-default.desktop");
        if (scenario == QLatin1String("mixed-different") || scenario == QLatin1String("suggested")) {
            const auto offers = KFileItemActions::associatedApplications(scenario == QLatin1String("suggested")
                ? QStringList{QStringLiteral("text/plain")} : QStringList{QStringLiteral("text/plain"), QStringLiteral("image/png")});
            if (!offers.isEmpty()) expected = offers.first()->storageId();
        }
        check(firstApp && ids.first() == expected, QStringLiteral("default or first associated application leads submenu"));
        check(ids.count(expected) == 1, QStringLiteral("application appears once in submenu"));
        check(rootOpen && menu.actions().contains(rootOpen), QStringLiteral("root Open retained"));
        if (rootOpen) check(QString(rootLabel).remove(QLatin1Char('&')) == QStringLiteral("Open"),
                            QStringLiteral("root label remains Open"));
        if (firstApp) check(firstApp->text().section(QLatin1Char('\t'), 0, 0).remove(QLatin1Char('&'))
                              == firstApp->data().value<KService::Ptr>()->name(),
                            QStringLiteral("submenu displays application name"));
        if (scenario == QLatin1String("multi") || scenario == QLatin1String("multiple")) {
            check(ids.contains(QStringLiteral("qa-other.desktop")), QStringLiteral("other associated application retained"));
            check(submenu->actions().last() == chooser, QStringLiteral("chooser follows applications"));
        }
        if (firstApp && qEnvironmentVariableIsSet("WINIX_OPENWITH_ACTIVATE")) {
            if (submenu) submenu->hide();
            menu.hide();
            firstApp->trigger();
            const auto marker = qEnvironmentVariable("WINIX_OPENWITH_MARKER");
            for (int elapsed = 0; elapsed < 5000 && !QFile::exists(marker); elapsed += 50) QTest::qWait(50);
            QFile result(marker);
            check(result.open(QIODevice::ReadOnly), QStringLiteral("named entry launches application"));
            QJsonArray expectedPaths;
            for (const auto &item : selection) expectedPaths.append(item.localPath());
            check(QJsonDocument::fromJson(result.readAll()).array() == expectedPaths, QStringLiteral("launch receives every selected path exactly"));
        }
    }
    if (submenu) submenu->hide();
    menu.hide();
    qInfo() << "failures" << failures;
    return failures != 0;
}
