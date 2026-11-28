// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

static int checkMenuLayout(QApplication &app)
{
    const bool arabic = qEnvironmentVariable("WINIX_MENU_LANGUAGE") == u"ar";
    if (arabic) {
        KLocalizedString::setLanguages({u"ar"_s});
        app.setLayoutDirection(Qt::RightToLeft);
    }
    const auto text = [](const char *label) {
        return i18ndc("winixexplorer-context-menu", "Menu command", label);
    };
    QWidget owner;
    owner.resize(600, 440);
    owner.show();
    verify(QTest::qWaitForWindowExposed(&owner), u"layout: owner is exposed"_s);

    QMenu source(&owner);
    WinixExplorer::ContextMenu::mark(source, "A3");
    auto *opening = source.addAction(text("Open"));
    WinixExplorer::ContextMenu::mark(opening, "open");
    source.setDefaultAction(opening);
    auto *path = source.addAction(u"Original &location"_s);
    WinixExplorer::ContextMenu::mark(path, "copy path");
    path->setObjectName(u"copy_location"_s);
    path->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_C));
    path->setToolTip(u"Original tooltip"_s);
    auto *extension = source.addAction(u"Extension command"_s);
    auto *disabled = source.addAction(u"Unavailable extension command"_s);
    disabled->setEnabled(false);
    auto *properties = source.addAction(text("Properties"));
    WinixExplorer::ContextMenu::mark(properties, "properties");
    const auto actions = source.actions();
    const auto shortcut = path->shortcut();
    int triggered = 0;
    QObject::connect(path, &QAction::triggered, &owner, [&] { ++triggered; });
    QAction *chosen = nullptr;
    open(u"layout-labels"_s, [&] { chosen = WinixExplorer::ContextMenu::exec(source, owner.mapToGlobal(QPoint(40, 40))); }, text("Copy as path"));
    verify(chosen == path && triggered == 1, u"layout: original action identity and callback are retained"_s);
    verify(source.actions() == actions && source.defaultAction() == opening, u"layout: source order and default are unchanged"_s);
    verify(path->text() == u"Original &location" && path->toolTip() == u"Original tooltip" && path->shortcut() == shortcut,
           u"layout: original label, tooltip and shortcut are restored"_s);
    verify(extension->isEnabled() && !disabled->isEnabled(), u"layout: extra-action availability is unchanged"_s);
    QTimer nativeUpdate;
    QObject::connect(&nativeUpdate, &QTimer::timeout, &owner, [&] {
        if (auto *popup = qobject_cast<QMenu *>(QApplication::activePopupWidget()); popup && layoutOf(*popup)) {
            nativeUpdate.stop();
            path->setText(u"Updated native location"_s);
            verify(plain(path->text()) == text("Copy as path"), u"layout: native updates preserve the presented accessible label"_s);
        }
    });
    nativeUpdate.start(15);
    open(u"layout-native-label-update"_s, [&] { WinixExplorer::ContextMenu::exec(source, owner.mapToGlobal(QPoint(40, 40))); });
    nativeUpdate.stop();
    verify(path->text() == u"Updated native location" && triggered == 1,
           u"layout: latest native text is restored without firing a callback"_s);
    if (arabic) {
        verify(text("Copy as path") == u"انسخ المسار", u"layout: staged Arabic catalog is loaded"_s);
        verify(text("Delete Permanently") == u"احذف نهائيًا", u"layout: permanent deletion is translated"_s);
    }

    QMenu drop(&owner);
    WinixExplorer::ContextMenu::mark(drop, "F1");
    auto *desktop = drop.addAction(text("Create shortcut here"));
    WinixExplorer::ContextMenu::mark(desktop, "create shortcuts here");
    auto *link = drop.addAction(text("Link Here"));
    link->setData(QVariant::fromValue(Qt::LinkAction));
    desktop->setToolTip(u"Original desktop hint"_s);
    link->setToolTip(u"Original link hint"_s);
    bool inspected = false;
    QTimer hints;
    QObject::connect(&hints, &QTimer::timeout, &owner, [&] {
        auto *popup = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (!popup || !layoutOf(*popup)) return;
        inspected = true;
        verify(popup->toolTipsVisible(), u"layout: drop explanations are visible"_s);
        verify(desktop->toolTip().contains(u".desktop"), u"layout: desktop shortcut explanation"_s);
        verify(link->toolTip() == text("Create a filesystem symbolic link to each original item."), u"layout: symbolic-link explanation"_s);
        popup->close();
        hints.stop();
    });
    hints.start(25);
    WinixExplorer::ContextMenu::exec(drop, owner.mapToGlobal(QPoint(40, 40)));
    QTest::qWait(50);
    verify(inspected && desktop->toolTip() == u"Original desktop hint" && link->toolTip() == u"Original link hint",
           u"layout: temporary drop explanations restore their original values"_s);

    if (!arabic) {
        const auto add = [](QMenu &menu, const char *label, const char *key) {
            auto *action = menu.addAction(QString::fromUtf8(label));
            WinixExplorer::ContextMenu::mark(action, key);
            return action;
        };
        QMenu trash(&owner);
        WinixExplorer::ContextMenu::mark(trash, "C4");
        add(trash, "Open", "open");
        add(trash, "Open in New Tab", "open tab");
        add(trash, "Open in New Window", "open window");
        add(trash, "Empty Trash", "empty trash")->setEnabled(false);
        auto *configure = add(trash, "Configure Trash…", "configure trash");
        int configured = 0;
        QObject::connect(configure, &QAction::triggered, &owner, [&] { ++configured; });
        open(u"layout-C4"_s, [&] { WinixExplorer::ContextMenu::exec(trash, owner.mapToGlobal(QPoint(40, 40))); }, u"Configure Recycle Bin…"_s);
        verify(configured == 1 && configure->text() == u"Configure Trash…", u"layout: Recycle Bin terminology preserves the original action"_s);

        QMenu device(&owner);
        WinixExplorer::ContextMenu::mark(device, "C5");
        add(device, "Open", "open");
        add(device, "Open in New Tab", "open tab");
        add(device, "Open in New Window", "open window");
        auto *unmount = add(device, "Unmount", "teardown");
        unmount->setEnabled(false);
        auto *manager = add(device, "Reformat or Edit with Partition Manager", "partition manager");
        add(device, "Change Drive Letter", "change drive letter");
        add(device, "Properties", "properties");
        int managed = 0;
        QObject::connect(manager, &QAction::triggered, &owner, [&] { ++managed; });
        open(u"layout-C5"_s, [&] { WinixExplorer::ContextMenu::exec(device, owner.mapToGlobal(QPoint(40, 40))); }, u"Open in KDE Partition Manager"_s);
        verify(managed == 1 && !unmount->isEnabled() && manager->text() == u"Reformat or Edit with Partition Manager",
               u"layout: device action identity and availability survive terminology/order changes"_s);

        QMenu folders(&owner);
        WinixExplorer::ContextMenu::mark(folders, "C6");
        add(folders, "Copy", "copy");
        add(folders, "Cut", "cut");
        add(folders, "Rename…", "rename");
        add(folders, "Move to Trash", "trash");
        auto *remove = add(folders, "Delete", "delete");
        add(folders, "Properties", "properties");
        int removed = 0;
        QObject::connect(remove, &QAction::triggered, &owner, [&] { ++removed; });
        open(u"layout-C6"_s, [&] { WinixExplorer::ContextMenu::exec(folders, owner.mapToGlobal(QPoint(40, 40))); }, u"Delete Permanently"_s);
        verify(removed == 1 && remove->text() == u"Delete", u"layout: explicit permanent-deletion label keeps the native callback"_s);
    }

    QTemporaryDir directory;
    QDir root(directory.path());
    root.mkdir(u"Source"_s);
    root.mkdir(u"Destination"_s);
    root.mkdir(u"Source/Folder"_s);
    root.mkdir(u"Source/Other"_s);
    QFile first(root.filePath(u"Source/One.txt"_s));
    QFile second(root.filePath(u"Source/Two.txt"_s));
    fixture(first); fixture(second);
    const auto linkPath = root.filePath(u"Source/One-link.txt"_s);
    verify(QFile::link(first.fileName(), linkPath), u"layout: symbolic-link fixture"_s);
    GeneralSettings::self()->setLockPanels(false);
    ContextMenuSettings::setShowCopyToOtherSplitView(true);
    ContextMenuSettings::setShowMoveToOtherSplitView(true);
    WinixExplorerMainWindow window;
    window.resize(1100, 750);
    const auto location = QUrl::fromLocalFile(root.filePath(u"Source"_s));
    const auto destination = QUrl::fromLocalFile(root.filePath(u"Destination"_s));
    window.openDirectories({location}, false);
    window.show();
    verify(QTest::qWaitForWindowExposed(&window), u"layout: split-view window is exposed"_s);
    auto *page = window.findChild<WinixExplorerTabWidget *>()->currentTabPage();
    page->setSplitViewEnabled(true, WithoutAnimation, destination);
    if (page->activeViewContainer() != page->primaryViewContainer()) {
        page->switchActiveView();
    }
    auto *active = window.activeViewContainer();
    active->setUrl(location);
    page->inactiveViewContainer()->setUrl(destination);
    auto *controller = active->view()->findChild<KItemListContainer *>()->controller();
    auto *model = qobject_cast<KFileItemModel *>(controller->model());
    verify(waitFor([&] { return model->index(QUrl::fromLocalFile(first.fileName())) >= 0
                                  && page->inactiveViewContainer()->rootItem().url() == destination; }),
           u"layout: both split-view locations are loaded"_s);
    const KFileItem file(QUrl::fromLocalFile(first.fileName()));
    const KFileItem otherFile(QUrl::fromLocalFile(second.fileName()));
    const KFileItem linkedFile(QUrl::fromLocalFile(linkPath));
    const KFileItem folder(QUrl::fromLocalFile(root.filePath(u"Source/Folder"_s)));
    const KFileItem otherFolder(QUrl::fromLocalFile(root.filePath(u"Source/Other"_s)));
    for (const auto &[id, items] : QList<QPair<QString, KFileItemList>>{
             {u"A2"_s, {file}}, {u"A3"_s, {folder}}, {u"A4"_s, {linkedFile}}, {u"A5"_s, {file, otherFile}},
             {u"A6"_s, {folder, otherFolder}}, {u"A7"_s, {file, folder}}, {u"A8"_s, {file}},
             {u"A9"_s, {file}}, {u"A9-folder"_s, {folder}}, {u"A10"_s, {file}}, {u"A10-folder"_s, {folder}}}) {
        KItemSet indexes;
        for (const auto &item : items) indexes.insert(model->index(item.url()));
        verify(!indexes.contains(-1), id + u": selected items are visible"_s);
        controller->selectionManager()->endAnchoredSelection();
        controller->selectionManager()->setSelectedItems(indexes);
        controller->selectionManager()->setCurrentItem(indexes.first());
        verify(waitFor([&] { return active->view()->selectedItems().size() == items.size(); }), id + u": real selection is active"_s);
        QTest::qWait(100);
        const auto contextUrl = id == u"A8" ? QUrl(u"filenamesearch:/?search=One"_s)
            : id.startsWith(u"A9") ? QUrl(items.first().isDir() ? u"recentlyused:/locations"_s : u"recentlyused:/files"_s)
            : id.startsWith(u"A10") ? QUrl(u"timeline:/today"_s) : location;
        open(u"layout-split-"_s + id, [&] {
            active->view()->requestContextMenu(window.mapToGlobal(QPoint(300, 180)), items.first(), items, contextUrl);
        });
        const auto rows = QJsonDocument::fromJson([&] {
            QFile capture(artifacts + u"/"_s + theme + u"-layout-split-"_s + id + u".json"_s);
            capture.open(QIODevice::ReadOnly); return capture.readAll();
        }()).array();
        int copied = -1, moved = -1, end = -1;
        for (int i = 0; i < rows.size(); ++i) {
            const auto row = rows[i].toObject();
            const auto key = row.value(u"key"_s).toString();
            if (key == u"copy_to_inactive_split_view") copied = i;
            if (key == u"move_to_inactive_split_view") moved = i;
            if (key == u"properties") end = i;
        }
        verify(copied >= 0 && moved == copied + 1 && end > moved, id + u": split destinations precede Properties in a fixed order"_s);
        if (copied >= 0) verify(rows[copied].toObject().value(u"enabled"_s).toBool(), id + u": copying to the other directory remains available"_s);
    }
    if (auto *dock = window.findChild<QDockWidget *>(u"foldersDock"_s)) {
        dock->show(); QTest::qWait(150);
        open(u"layout-D8"_s, [&] { context(*dock, QPoint(8, 8)); });
    }
    qInfo() << "Failures" << failures.size();
    return failures.isEmpty() ? 0 : 1;
}
