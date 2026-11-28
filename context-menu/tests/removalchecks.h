// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "menuoperation.h"

namespace
{
void checkRemovalMenus(WinixExplorerMainWindow &window, const QString &root,
                       const auto &popup, const auto &select, const auto &checkCopiedPaths)
{
    const auto removalDirectory = QDir(root).filePath(u"RemovalFixtures"_s);
    verify(QDir().mkdir(removalDirectory), u"created the removal fixture directory"_s);
    const auto removalUrl = QUrl::fromLocalFile(removalDirectory);
    for (const auto &surface : {u"A2"_s, u"A3"_s, u"A4"_s, u"A4-folder"_s, u"A4-dangling"_s, u"A5"_s, u"A6"_s, u"A7"_s,
                               u"A8"_s, u"A9"_s, u"A9-folder"_s, u"A10"_s, u"A10-folder"_s}) {
        const bool isFolder = surface == u"A3" || surface == u"A4-folder" || surface == u"A6" || surface == u"A9-folder" || surface == u"A10-folder";
        const bool symbolicLink = surface.startsWith(u"A4");
        const bool danglingLink = surface == u"A4-dangling";
        const bool mixedSelection = surface == u"A7";
        const bool multiple = surface == u"A5" || surface == u"A6" || mixedSelection;
        const auto removalPopup = [&](const KFileItemList &items) {
            if (surface == u"A9" || surface == u"A9-folder") {
                const auto recent = recentFileItem(items.first());
                window.activeViewContainer()->view()->requestContextMenu(window.mapToGlobal(QPoint(320, 280)), recent, {recent},
                                                                       QUrl(surface == u"A9-folder" ? u"recentlyused:/locations"_s : u"recentlyused:/files"_s));
            } else if (surface == u"A10" || surface == u"A10-folder") {
                window.activeViewContainer()->view()->requestContextMenu(window.mapToGlobal(QPoint(320, 280)), items.first(), items,
                                                                       QUrl(u"timeline:/today/"_s));
            } else if (surface == u"A8") {
                window.activeViewContainer()->view()->requestContextMenu(window.mapToGlobal(QPoint(320, 280)), items.first(), items,
                                                                       QUrl(u"filenamesearch:/?search=Fixture"_s));
            } else {
                popup(items.first(), items);
            }
        };
        const auto createRemovalFixture = [&](const QString &name, bool folderFixture) {
            const auto path = QDir(removalDirectory).filePath(name);
            const auto target = symbolicLink ? path + u"-target"_s : path;
            if (!danglingLink) {
                if (folderFixture) {
                    verify(QDir().mkdir(target), surface + u": created the fixture folder"_s);
                }
                QFile contents(folderFixture ? target + u"/Contents.txt"_s : target);
                fixture(contents);
            }
            if (symbolicLink) {
                verify(QFile::link(target, path), surface + u": created the removal fixture symbolic link"_s);
            }
            return KFileItem(QUrl::fromLocalFile(path));
        };
        const auto createRemovalSelection = [&](const QString &name) {
            const auto prefix = QFileInfo(root).fileName() + u"-"_s + surface + u"-"_s;
            if (multiple) {
                return KFileItemList{createRemovalFixture(prefix + u"1-"_s + name, isFolder),
                                     createRemovalFixture(prefix + u"2-"_s + name, isFolder || mixedSelection)};
            }
            return KFileItemList{createRemovalFixture(prefix + name, isFolder)};
        };
        const auto verifyExistence = [](const KFileItemList &items, bool exists) {
            return std::all_of(items.cbegin(), items.cend(), [exists](const KFileItem &item) {
                const QFileInfo info(item.localPath());
                return (info.exists() || info.isSymLink()) == exists;
            });
        };
        const auto permanentItems = createRemovalSelection(isFolder ? u"PermanentDeleteFixture"_s : u"PermanentDeleteFixture.txt"_s);
        const auto trashedItems = createRemovalSelection(isFolder ? u"TrashFolderFixture"_s : u"TrashFileFixture.txt"_s);
        const auto verifyLinkTargets = [&] {
            if (!symbolicLink) {
                return;
            }
            for (const auto &item : permanentItems + trashedItems) {
                const QString target = item.localPath() + u"-target"_s;
                if (danglingLink) {
                    verify(!QFileInfo::exists(target), surface + u": missing target remains absent"_s);
                } else {
                    QFile contents(isFolder ? target + u"/Contents.txt"_s : target);
                    verify(contents.open(QIODevice::ReadOnly) && contents.readAll() == "context menu fixture\n",
                           surface + u": link target and its contents are preserved"_s);
                }
            }
        };
        window.changeUrl(removalUrl);
        verify(waitFor([&] { return window.activeViewContainer()->url().matches(removalUrl, QUrl::StripTrailingSlash); }),
               surface + u": opened the removal fixture directory"_s);
        const auto openDeleteConfirmation = [&]() -> KMessageDialog * {
            select(permanentItems);
            open(surface + u"-delete"_s, [&] { removalPopup(permanentItems); }, u"Delete Permanently"_s);
            KMessageDialog *confirmation = nullptr;
            verify(waitFor([&] { return (confirmation = qobject_cast<KMessageDialog *>(QApplication::activeModalWidget())) != nullptr; }),
                   surface + u": permanent deletion opens the native confirmation dialog"_s);
            verify(verifyExistence(permanentItems, true), surface + u": the selection is intact while confirmation is pending"_s);
            return confirmation;
        };
        if (auto *confirmation = openDeleteConfirmation()) {
            confirmation->reject();
            verify(verifyExistence(permanentItems, true), surface + u": cancelling preserves the selected items"_s);
            verifyLinkTargets();
        }
        if (auto *confirmation = openDeleteConfirmation()) {
            confirmation->done(KMessageDialog::PrimaryAction);
            verify(waitFor([&] { return verifyExistence(permanentItems, false); }), surface + u": confirming removes the selected items"_s);
            verifyLinkTargets();
        }

        select(trashedItems);
        MenuOperation trashOperation(MenuOperation::Kind::Trash, trashedItems.urlList());
        open(surface + u"-trash"_s, [&] { removalPopup(trashedItems); }, u"Move to Recycle Bin"_s);
        const bool trashed = trashOperation.wait(surface + u" Move to Recycle Bin"_s);
        verify(trashed, surface + u": native Move to Recycle Bin job completed successfully"_s);
        if (!trashed) {
            return;
        }
        verify(verifyExistence(trashedItems, false), surface + u": Move to Recycle Bin removed the selection from its original location"_s);
        verifyLinkTargets();
        auto *trashView = window.activeViewContainer()->view();
        QSignalSpy trashLoaded(trashView, &WinixExplorerView::directoryLoadingCompleted);
        window.changeUrl(QUrl(u"trash:/"_s));
        verify(QTest::qWaitFor([&] { return !trashLoaded.isEmpty(); }, 15000), surface + u": trash directory listing completed"_s);
        auto *trashModel = qobject_cast<KFileItemModel *>(trashView->findChild<KItemListContainer *>()->controller()->model());
        KFileItemList trashSelection;
        verify(QTest::qWaitFor([&] {
            trashSelection.clear();
            for (int index = 0; index < trashModel->count(); ++index) {
                const auto item = trashModel->fileItem(index);
                const bool matches = std::any_of(trashedItems.cbegin(), trashedItems.cend(), [&item](const KFileItem &original) {
                    const auto name = original.name();
                    return item.name() == name || item.text() == name || item.name().endsWith(u"-"_s + name);
                });
                if (matches) {
                    trashSelection.append(item);
                }
            }
            return trashSelection.size() == trashedItems.size();
        }, 15000), surface + u": trash view loaded the selected items"_s);
        if (surface == u"A3") {
            open(u"A11"_s, [&] { popup({}, {}); });
            trashView->setSortRole("deletiontime");
            open(u"A11-view"_s, [&] { popup({}, {}); }, u"View"_s, true, {}, true);
            open(u"A11-sort"_s, [&] { popup({}, {}); }, u"Sort By"_s, true, {}, true);
            open(u"A11-group"_s, [&] { popup({}, {}); }, u"Group By"_s, true, {}, true);
            const auto chooseTrashLayout = [&](const QString &label) {
                open(u"A11-view-activation"_s, [&] { popup({}, {}); }, u"View"_s, true, {}, true, label);
            };
            for (const auto &[label, size] : {qMakePair(u"Extra large icons"_s, 256), qMakePair(u"Large icons"_s, 96),
                                              qMakePair(u"Medium icons"_s, 48), qMakePair(u"Small icons"_s, 16)}) {
                chooseTrashLayout(label);
                verify(trashView->viewMode() == WinixExplorerView::IconsView
                           && trashView->zoomLevel() == ZoomLevelInfo::zoomLevelForIconSize(QSize(size, size)),
                       u"A11 View: activated "_s + label);
            }
            for (const auto &[label, mode] : {qMakePair(u"List"_s, WinixExplorerView::CompactView),
                                              qMakePair(u"Details"_s, WinixExplorerView::ExplorerDetailsView),
                                              qMakePair(u"Tiles"_s, WinixExplorerView::TilesView),
                                              qMakePair(u"Content"_s, WinixExplorerView::ContentView),
                                              qMakePair(u"Details Tree"_s, WinixExplorerView::DetailsView)}) {
                chooseTrashLayout(label);
                verify(trashView->viewMode() == mode, u"A11 View: activated "_s + label);
            }
        }
        if (trashSelection.size() == trashedItems.size()) {
            select(trashSelection);
            const auto restoreScenario = multiple ? surface + u"-restore"_s : (isFolder ? u"A12"_s : u"A12-restore-file"_s);
            if (!multiple) {
                open(restoreScenario + u"-copy-path"_s, [&] { popup(trashSelection.first(), trashSelection); }, u"Copy as path"_s);
                checkCopiedPaths(trashSelection, restoreScenario + u" single-item path"_s);
            }
            MenuOperation restoreOperation(MenuOperation::Kind::Restore, trashSelection.urlList());
            open(restoreScenario, [&] { popup(trashSelection.first(), trashSelection); }, u"Restore"_s);
            const bool restored = restoreOperation.wait(surface + u" Restore"_s);
            verify(restored, surface + u": native Restore job completed successfully"_s);
            if (!restored) {
                return;
            }
            verify(std::all_of(trashedItems.cbegin(), trashedItems.cend(), [](const KFileItem &item) {
                    if (item.isLink()) {
                        const QFileInfo info(item.localPath());
                        return info.isSymLink() && info.symLinkTarget() == item.localPath() + u"-target"_s;
                    }
                    return QFileInfo::exists(item.isDir() ? item.localPath() + u"/Contents.txt"_s : item.localPath());
                }), surface + u": Restore returned the selection to its original location"_s);
            for (const auto &item : trashedItems) {
                if (!item.isLink()) {
                    QFile contents(item.isDir() ? item.localPath() + u"/Contents.txt"_s : item.localPath());
                    verify(contents.open(QIODevice::ReadOnly) && contents.readAll() == "context menu fixture\n",
                           surface + u": restored contents are intact"_s);
                }
            }
            verify(QTest::qWaitFor([&] {
                return std::all_of(trashSelection.cbegin(), trashSelection.cend(), [trashModel](const KFileItem &item) {
                    return trashModel->index(item.url()) < 0;
                });
            }, 15000), surface + u": restored selection is removed from the trash view"_s);
            verifyLinkTargets();
        }
    }

    const auto trashPrefix = QFileInfo(root).fileName() + u"-A12-"_s;
    const QStringList trashedNames{trashPrefix + u"file.txt"_s, trashPrefix + u"folder"_s};
    const QList<QUrl> trashSources{QUrl::fromLocalFile(QDir(removalDirectory).filePath(trashedNames.first())),
                                  QUrl::fromLocalFile(QDir(removalDirectory).filePath(trashedNames.last()))};
    QFile trashFile(trashSources.first().toLocalFile());
    fixture(trashFile);
    verify(QDir().mkdir(trashSources.last().toLocalFile()), u"A12: independent folder fixture"_s);
    QFile trashContents(QDir(trashSources.last().toLocalFile()).filePath(u"Contents.txt"_s));
    fixture(trashContents);
    verify(KIO::trash(trashSources, KIO::HideProgressInfo)->exec(), u"A12: moved both fixtures to the Recycle Bin"_s);
    auto *trashView = window.activeViewContainer()->view();
    auto *trashModel = qobject_cast<KFileItemModel *>(trashView->findChild<KItemListContainer *>()->controller()->model());
    KFileItemList trashItems;
    verify(waitFor([&] {
        trashItems.clear();
        for (int index = 0; index < trashModel->count(); ++index) {
            const auto item = trashModel->fileItem(index);
            if (trashedNames.contains(item.text())) {
                trashItems.append(item);
            }
        }
        return trashItems.size() == trashSources.size();
    }), u"A12: both trashed fixtures are visible"_s);
    if (trashItems.size() == trashSources.size()) {
        select(trashItems);
        open(u"A12-multiple-copy-path"_s, [&] { popup(trashItems.first(), trashItems); }, u"Copy as path"_s);
        checkCopiedPaths(trashItems, u"A12"_s);
        MenuOperation restoreOperation(MenuOperation::Kind::Restore, trashItems.urlList());
        open(u"A12-multiple-restore"_s, [&] { popup(trashItems.first(), trashItems); }, u"Restore"_s);
        verify(restoreOperation.wait(u"A12 multiple Restore"_s), u"A12: native batch Restore job completed successfully"_s);
        verify(waitFor([&] { return QFileInfo::exists(trashSources.first().toLocalFile())
                                      && QFileInfo::exists(trashSources.last().toLocalFile()); }),
               u"A12: restored both fixtures"_s);
    }

}
}
