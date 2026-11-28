// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "winixexplorerplacesmodelsingleton.h"
#include "panels/sidebaricons/sidebaricons.h"
#include "storage/placesgrouping.h"

#include <KIO/DesktopExecParser>
#include <KService>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVirtualObject>
#include <QStandardPaths>

namespace
{
class CPanelLinkingFixture final : public QDBusVirtualObject
{
public:
    QList<QDBusMessage> calls;
    QString introspect(const QString &) const override { return {}; }
    bool handleMessage(const QDBusMessage &message, const QDBusConnection &bus) override
    {
        if (message.interface() != u"org.kde.ActivityManager.ResourcesLinking") return false;
        calls.append(message);
        bus.send(message.createReply());
        return true;
    }
};

int checkCPanels(QApplication &app)
{
    auto bus = QDBusConnection::sessionBus();
    CPanelLinkingFixture linking;
    verify(bus.registerService(u"org.kde.plasmashell"_s), u"C panels: isolated Plasma service"_s);
    verify(bus.registerService(u"org.kde.ActivityManager"_s), u"C panels: isolated Activities service"_s);
    verify(bus.registerVirtualObject(u"/ActivityManager/Resources/Linking"_s, &linking), u"C panels: isolated favorite endpoint"_s);
    GeneralSettings::self()->setLockPanels(false);
    QTemporaryDir temporary;
    QDir(temporary.path()).mkdir(u"Folder % $ ` quoted"_s);
    const auto initial = QUrl::fromLocalFile(temporary.path());
    const auto local = QUrl::fromLocalFile(temporary.path() + u"/Folder % $ ` quoted"_s);
    const QUrl remote(u"smb://qa-user:qa-secret@example.invalid/share"_s);
    const QUrl unsupported(u"dx-unsupported:/location"_s);
    WinixExplorerMainWindow window;
    window.resize(1050, 720);
    window.openDirectories({initial}, false);
    window.show();
    verify(QTest::qWaitForWindowExposed(&window), u"C panels: window exposed"_s);
    QTest::qWait(650);
    verify((ThisPc::plugin() == nullptr) == qEnvironmentVariableIsSet("WINIX_QA_NO_THISPC"), u"C panels: requested optional-plugin configuration"_s);
    auto *places = window.findChild<PlacesPanel *>();
    verify(places != nullptr, u"C panels: native Places view"_s);
    if (!places) return 1;
    auto *model = WinixExplorerPlacesModelSingleton::instance().placesModel();
    model->addPlace(u"Named local place"_s, local, u"folder"_s);
    model->addPlace(u"Named remote place"_s, remote, u"folder-network"_s);
    model->addPlace(u"Unsupported place"_s, unsupported, u"folder"_s);
    QTest::qWait(200);
    const auto find = [&](const QUrl &target) {
        for (int row = 0; row < places->model()->rowCount(); ++row) {
            const auto index = places->model()->index(row, 0);
            if (index.data(KFilePlacesModel::UrlRole).toUrl() == target) return index;
        }
        return QModelIndex{};
    };
    const auto popup = [&](const QUrl &target) {
        const auto index = find(target);
        verify(index.isValid(), u"C panels: expected bookmark exists"_s);
        places->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);
        places->scrollTo(index);
        QTest::qWait(80);
        const auto rect = places->visualRect(index);
        context(*places->viewport(), QPoint(rect.center().x(), rect.bottom() - 6));
    };
    open(u"C1"_s, [&] { context(*places->viewport(), QPoint(15, places->viewport()->height() - 8)); });
    for (int row = 0; row < places->model()->rowCount(); ++row) {
        const auto index = places->model()->index(row, 0);
        const auto group = index.data(KFilePlacesModel::GroupRole).toString();
        const auto previous = places->model()->index(row - 1, 0).data(KFilePlacesModel::GroupRole).toString();
        if (!group.isEmpty() && group != previous) {
            places->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);
            places->scrollTo(index); QTest::qWait(80);
            const auto rect = places->visualRect(index);
            open(u"C2"_s, [&] { context(*places->viewport(), QPoint(15, rect.top() + 3)); });
            break;
        }
    }
    open(u"C3"_s, [&] { popup(local); });
    const int tabs = window.findChild<QTabBar *>()->count();
    open(u"C3-open"_s, [&] { popup(local); }, u"Open"_s);
    verify(waitFor([&] { return window.activeViewContainer()->url() == local; }), u"C3 Open uses the current tab and clicked URL"_s);
    verify(window.findChild<QTabBar *>()->count() == tabs, u"C3 Open does not add a tab"_s);
    window.changeUrl(initial);

    const auto pin = [&](const QUrl &target, const QString &scenario, const QString &name) {
        linking.calls.clear();
        const auto icon = find(target).data(WinixExplorerPlacesModel::SidebarIconRole).value<QIcon>();
        open(scenario, [&] { popup(target); }, u"Pin to Start"_s);
        verify(waitFor([&] { return linking.calls.size() == 2; }), scenario + u": native favorite link completed"_s);
        if (linking.calls.size() != 2) return QString{};
        const auto resource = linking.calls.first().arguments().value(1).toString();
        verify(linking.calls.first().arguments().value(0).toString() == u"org.kde.plasma.favorites.applications", scenario + u": application favorite category"_s);
        const auto service = KService::serviceByStorageId(resource.mid(13));
        verify(resource.startsWith(u"applications:") && service && service->isValid(), scenario + u": discoverable native launcher"_s);
        if (service) {
            verify(service->name() == name && service->noDisplay(), scenario + u": clicked name without All Applications clutter"_s);
            verify(QImage(service->icon()).convertToFormat(QImage::Format_ARGB32) == icon.pixmap(128, 128).toImage().convertToFormat(QImage::Format_ARGB32), scenario + u": exact clicked artwork"_s);
            KIO::DesktopExecParser parser(*service, {});
            const auto arguments = parser.resultingArguments();
            verify(!arguments.isEmpty() && QUrl(arguments.last()) == target.adjusted(QUrl::RemovePassword), scenario + u": correct password-free target and Exec quoting"_s);
            verify(!QFile(service->entryPath()).exists() || !service->exec().contains(u"qa-secret"), scenario + u": launcher omits password"_s);
        }
        return resource;
    };
    const auto first = pin(local, u"C3-start"_s, u"Named local place"_s);
    verify(pin(local, u"C3-start-repeat"_s, u"Named local place"_s) == first && !first.isEmpty(), u"C3 repeated pin keeps the native favorite identity"_s);
    pin(remote, u"C3-remote-start"_s, u"Named remote place"_s);
    const QUrl network(u"remote:/"_s);
    if (!find(network).isValid()) {
        model->addPlace(u"Named virtual place"_s, network, u"network-workgroup"_s);
        QTest::qWait(100);
    }
    pin(network, u"C3-virtual-start"_s, find(network).data(Qt::DisplayRole).toString());
    open(u"C3-unsupported"_s, [&] { popup(unsupported); });
    bus.unregisterService(u"org.kde.plasmashell"_s);
    open(u"C3-no-start"_s, [&] { popup(local); });
    bus.registerService(u"org.kde.plasmashell"_s);
    const QUrl trash(u"trash:/"_s);
    open(u"C4"_s, [&] { popup(trash); });
    open(u"C4-open"_s, [&] { popup(trash); }, u"Open"_s);
    verify(waitFor([&] { return window.activeViewContainer()->url() == trash; }), u"C4 Open reaches the real trash view without emptying it"_s);
    window.changeUrl(initial);
    for (int row = 0; row < places->model()->rowCount(); ++row) {
        const auto index = places->model()->index(row, 0);
        const auto group = index.data(KFilePlacesModel::GroupRole).toString();
        if (group == u"Devices" || group == u"Removable Devices") {
            open(u"C5"_s, [&] { popup(index.data(KFilePlacesModel::UrlRole).toUrl()); });
            break;
        }
    }
    for (const auto &name : {u"foldersDock"_s, u"infoDock"_s}) {
        auto *dock = window.findChild<QDockWidget *>(name);
        verify(dock != nullptr, name + u": native dock exists"_s);
        if (!dock) continue;
        dock->show(); QTest::qWait(250);
        if (name == u"foldersDock") {
            auto *panel = dock->findChild<FoldersPanel *>();
            auto *tree = panel ? panel->findChild<KItemListContainer *>() : nullptr;
            if (tree) {
                auto *controller = tree->controller();
                const auto pos = panel->mapToGlobal(QPoint(30, 80));
                open(u"C7"_s, [&] { Q_EMIT controller->viewContextMenuRequested(pos); });
                verify(waitFor([&] { return controller->model() && controller->model()->count() > 0; }), u"C6 tree item loaded"_s);
                if (controller->model()->count() > 0) open(u"C6"_s, [&] { Q_EMIT controller->itemContextMenuRequested(0, pos); });
            }
        } else if (auto *panel = dock->widget()) {
            open(u"C8"_s, [&] { context(*panel); });
            for (auto *label : panel->findChildren<QLabel *>()) {
                if (label->isVisible() && label->textInteractionFlags() && !label->text().isEmpty()) {
                    open(u"C9"_s, [&] { context(*label); }); break;
                }
            }
        }
    }
    QPlainTextEdit preview(u"Preview fixture"_s, &window);
    preview.setObjectName(u"previewText"_s); preview.setReadOnly(true); preview.show();
    open(u"C10"_s, [&] { context(*preview.viewport()); }, u"Select All"_s);
    verify(preview.textCursor().hasSelection(), u"C10 native Select All remains functional"_s);
    preview.hide();
    QDockWidget terminal(&window);
    terminal.setObjectName(u"terminalDock"_s);
    auto *terminalText = new QLineEdit(u"terminal exclusion fixture"_s, &terminal);
    terminal.setWidget(terminalText); window.addDockWidget(Qt::LeftDockWidgetArea, &terminal); terminal.show();
    open(u"C11-excluded"_s, [&] { context(*terminalText); }, {}, false);
    app.clipboard()->clear();
    qInfo() << "Failures" << failures.size();
    return failures.isEmpty() ? 0 : 1;
}

int checkPlacesVisibility()
{
    const int phase = qEnvironmentVariableIntValue("WINIX_PLACES_VISIBILITY_PHASE");
    const bool thisPcAvailable = !qEnvironmentVariableIsSet("WINIX_QA_NO_THISPC");
    GeneralSettings::self()->setLockPanels(false);
    const QUrl network(u"remote:/"_s);
    const auto home = QUrl::fromLocalFile(QDir::homePath());
    WinixExplorerMainWindow window;
    window.resize(1050, 720);
    window.openDirectories({phase == 1 && thisPcAvailable ? ThisPc::url() : home}, false);
    window.show();
    verify(QTest::qWaitForWindowExposed(&window), u"visibility: window exposed"_s);
    QTest::qWait(650);
    auto *places = window.findChild<PlacesPanel *>();
    auto *model = WinixExplorerPlacesModelSingleton::instance().placesModel();
    verify(places && model, u"visibility: native Places model/view"_s);
    if (!places || !model) return 1;
    const auto source = [&](const QUrl &target) {
        for (int row = 0; row < model->rowCount(); ++row) {
            const auto index = model->index(row, 0);
            if (model->url(index) == target) return index;
        }
        return QModelIndex{};
    };
    const auto view = [&](const QUrl &target) {
        for (int row = 0; row < places->model()->rowCount(); ++row) {
            const auto index = places->model()->index(row, 0);
            if (index.data(KFilePlacesModel::UrlRole).toUrl() == target) return index;
        }
        return QModelIndex{};
    };
    const auto hidden = [&](const QUrl &target) {
        const auto index = view(target);
        return index.isValid() && places->isRowHidden(index.row());
    };
    verify(source(network).isValid(), u"visibility: native Network root exists"_s);
    verify(source(ThisPc::url()).isValid() == thisPcAvailable, u"visibility: optional This PC availability"_s);
    const auto background = [&] {
        places->selectionModel()->clear();
        auto pos = QPoint(15, places->viewport()->height() - 3);
        if (places->indexAt(pos).isValid()) {
            // A full panel has no empty bottom row. An invalid viewport index
            // selects the native background route without hitting a header.
            pos.setX(-2);
        }
        context(*places->viewport(), pos);
    };
    const auto header = [&] {
        QString previous;
        for (int row = 0; row < places->model()->rowCount(); ++row) {
            if (places->isRowHidden(row)) continue;
            const auto index = places->model()->index(row, 0);
            const auto group = index.data(KFilePlacesModel::GroupRole).toString();
            if (!group.isEmpty() && group != previous) {
                places->scrollTo(index);
                places->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);
                QTest::qWait(80);
                const auto rect = places->visualRect(index);
                context(*places->viewport(), QPoint(15, rect.top() + 3));
                return;
            }
            previous = group;
        }
        verify(false, u"visibility: visible section header exists"_s);
    };
    const auto menus = [&](const QString &suffix) {
        open(u"C1"_s + suffix, background);
        open(u"C2"_s + suffix, header);
    };
    const auto snapshot = [&] {
        QJsonObject state;
        for (int row = 0; row < model->rowCount(); ++row) {
            const auto index = model->index(row, 0);
            const auto url = model->url(index);
            if (!model->isDevice(index) && url != ThisPc::url() && url != network) {
                state.insert(url.toString(), index.data(KFilePlacesModel::HiddenRole).toBool());
            }
        }
        return state;
    };
    const auto statePath = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/visibility-other-state.json"_s;
    const QUrl otherRemote(u"sftp://visibility.invalid/kept"_s);
    if (phase == 0) {
        const auto folder = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/visibility-other-folder"_s;
        QDir().mkpath(folder);
        model->addPlace(u"Other local bookmark"_s, QUrl::fromLocalFile(folder), u"folder"_s);
        model->addPlace(u"Other pinned network bookmark"_s, otherRemote, u"folder-network"_s);
        WinixExplorer::PlacesGrouping::pin(*model, source(otherRemote));
        QTest::qWait(150);
        QFile output(statePath);
        verify(output.open(QIODevice::WriteOnly), u"visibility: save unrelated-state snapshot"_s);
        output.write(QJsonDocument(snapshot()).toJson()); output.close();
        menus(u"-initial"_s);
        if (thisPcAvailable) {
            window.changeUrl(ThisPc::url()); QTest::qWait(150);
            open(u"C1-hide-thispc"_s, background, u"Show This PC"_s);
            verify(waitFor([&] { return hidden(ThisPc::url()); }), u"visibility: hide current This PC immediately"_s);
        }
        window.changeUrl(network); QTest::qWait(150);
        open(u"C2-hide-network"_s, header, u"Show Network"_s);
        verify(waitFor([&] { return hidden(network); }), u"visibility: hide current Network immediately"_s);
        verify(!hidden(otherRemote), u"visibility: hiding Network leaves the explicit network pin visible"_s);
        window.changeUrl(home); QTest::qWait(100);
        if (thisPcAvailable) { window.changeUrl(ThisPc::url()); QTest::qWait(100); }
        window.changeUrl(network); QTest::qWait(100);
        verify(hidden(network) && (!thisPcAvailable || hidden(ThisPc::url())), u"visibility: navigating to hidden roots does not reveal them"_s);
        places->setShowAll(true); QTest::qWait(200);
        verify(!hidden(network), u"visibility: Show All Entries temporarily reveals hidden roots"_s);
        places->setShowAll(false);
        verify(waitFor([&] { return hidden(network); }), u"visibility: ending Show All hides the current root again"_s);
        menus(u"-hidden"_s);
    } else if (phase == 1) {
        verify(hidden(network) && (!thisPcAvailable || hidden(ThisPc::url())), u"visibility: fresh process restores hidden roots, including current This PC"_s);
        menus(u"-restart-hidden"_s);
        if (thisPcAvailable) open(u"C2-show-thispc"_s, header, u"Show This PC"_s);
        model->setGroupHidden(model->groupType(source(network)), true);
        QTest::qWait(200);
        verify(!hidden(otherRemote), u"visibility: Remote section hiding leaves the explicit Places pin visible"_s);
        open(u"C1-show-network"_s, background, u"Show Network"_s);
        verify(waitFor([&] { return !hidden(network) && (!thisPcAvailable || !hidden(ThisPc::url())); }), u"visibility: show restores item and reveals its containing section"_s);
        menus(u"-shown"_s);
    } else {
        verify(!hidden(network) && (!thisPcAvailable || !hidden(ThisPc::url())), u"visibility: second fresh process restores shown roots"_s);
        menus({});
    }
    QFile input(statePath);
    verify(input.open(QIODevice::ReadOnly), u"visibility: read unrelated-state snapshot"_s);
    const auto expected = QJsonDocument::fromJson(input.readAll()).object();
    const auto actual = snapshot();
    for (auto item = expected.begin(); item != expected.end(); ++item) {
        verify(actual.contains(item.key()) && actual.value(item.key()) == item.value(), u"visibility: unrelated bookmark state preserved"_s);
    }
    QTest::qWait(200);
    qInfo() << "Visibility phase" << phase << "verified";
    qInfo() << "Failures" << failures.size();
    return failures.isEmpty() ? 0 : 1;
}
}
