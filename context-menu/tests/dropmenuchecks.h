// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// Reuses the integration probe's menu recorder and isolated temporary files.
static int checkDropMenus(QApplication &app)
{
    QTemporaryDir directory;
    const QDir root(directory.path());
    verify(root.mkdir(u"Destination"_s), u"F1 temporary destination"_s);
    verify(root.mkdir(u"Folder"_s), u"F1 temporary source folder"_s);
    QFile sourceFile(root.filePath(u"Arabic العربية file.txt"_s));
    fixture(sourceFile);
    const auto source = QUrl::fromLocalFile(sourceFile.fileName());
    const auto folder = QUrl::fromLocalFile(root.filePath(u"Folder"_s));
    const auto destination = QUrl::fromLocalFile(root.filePath(u"Destination"_s));
    QWidget window;
    window.resize(500, 300);
    window.show();
    verify(QTest::qWaitForWindowExposed(&window), u"F1 window exposed"_s);
    app.clipboard()->setText(u"F1 clipboard sentinel"_s);

    const auto drop = [&](const QString &scenario, const QList<QUrl> &sources, const QUrl &target, const QString &choice) {
        QObject guard;
        QList<QUrl> created;
        bool done = false;
        int error = -1;
        QMimeData mime;
        mime.setUrls(sources);
        open(scenario, [&] {
            QDropEvent event(QPointF(20, 20), Qt::CopyAction | Qt::MoveAction | Qt::LinkAction,
                             &mime, Qt::RightButton, Qt::NoModifier);
            auto *job = DragAndDropHelper::dropUrls(target, &event, &window);
            verify(job != nullptr, scenario + u": drop job created"_s);
            if (job) {
                QObject::connect(job, &KIO::DropJob::itemCreated, &guard, [&](const QUrl &url) { created.append(url); });
                QObject::connect(job, &KJob::result, &guard, [&](KJob *result) {
                    error = result->error();
                    done = true;
                });
            }
            QTest::qWait(300);
        }, choice);
        verify(waitFor([&] { return done; }), scenario + u": drop job finished"_s);
        verify(error == (choice == u"Cancel" ? KIO::ERR_USER_CANCELED : 0), scenario + u": expected job result"_s);
        verify(app.clipboard()->text() == u"F1 clipboard sentinel", scenario + u": clipboard unchanged"_s);
        return created;
    };
    const auto verifyShortcut = [&](const QUrl &created, const QUrl &target) {
        verify(created.isLocalFile() && QFileInfo::exists(created.toLocalFile()), u"F1 shortcut exists"_s);
        verify(!QFileInfo(created.toLocalFile()).isSymLink(), u"F1 shortcut is distinct from a filesystem link"_s);
        KDesktopFile file(created.toLocalFile());
        verify(file.desktopGroup().readEntry("Type", QString()) == u"Link", u"F1 desktop shortcut type"_s);
        verify(QUrl(file.desktopGroup().readEntry("URL", QString())) == target, u"F1 shortcut preserves its exact target"_s);
    };

    const auto first = drop(u"F1"_s, {source}, destination, u"Create shortcut here"_s);
    verify(first.size() == 1, u"F1 one itemCreated signal for one shortcut"_s);
    if (first.size() == 1) verifyShortcut(first.first(), source);
    verify(QFileInfo::exists(sourceFile.fileName()), u"F1 original file remains"_s);
    const auto repeated = drop(u"F1-collision"_s, {source}, destination, u"Create shortcut here"_s);
    verify(repeated.size() == 1 && !first.contains(repeated.value(0)), u"F1 duplicate gets a separate shortcut name"_s);
    if (repeated.size() == 1) verifyShortcut(repeated.first(), source);
    const auto multiple = drop(u"F1-multiple"_s, {source, folder}, destination, u"Create shortcut here"_s);
    verify(multiple.size() == 2, u"F1 creates shortcuts for both a file and a folder"_s);
    if (multiple.size() == 2) {
        verifyShortcut(multiple[0], source);
        verifyShortcut(multiple[1], folder);
    }
    const QDir shortcuts(destination.toLocalFile());
    const auto entries = shortcuts.entryList(QDir::Files);
    verify(entries.size() == 4, u"F1 four separate shortcut files without overwriting"_s);
    verify(drop(u"F1-cancel"_s, {source}, destination, u"Cancel"_s).isEmpty(), u"F1 cancel creates nothing"_s);
    verify(shortcuts.entryList(QDir::Files) == entries, u"F1 cancel preserves destination"_s);

    for (const auto &name : {u"Copy"_s, u"Move"_s, u"Link"_s}) verify(root.mkdir(name), u"F1 native-operation destination"_s);
    const auto copied = QDir(root.filePath(u"Copy"_s)).filePath(QFileInfo(sourceFile.fileName()).fileName());
    drop(u"F1-copy"_s, {source}, QUrl::fromLocalFile(root.filePath(u"Copy"_s)), u"Copy Here"_s);
    verify(QFileInfo::exists(copied) && !QFileInfo(copied).isSymLink() && QFileInfo::exists(sourceFile.fileName()),
           u"F1 native Copy Here retains the source and creates a regular copy"_s);
    drop(u"F1-link"_s, {source}, QUrl::fromLocalFile(root.filePath(u"Link"_s)), u"Link Here"_s);
    const auto linked = QDir(root.filePath(u"Link"_s)).filePath(QFileInfo(sourceFile.fileName()).fileName());
    verify(QFileInfo(linked).isSymLink() && QFileInfo(linked).symLinkTarget() == sourceFile.fileName(),
           u"F1 native Link Here remains a symbolic link"_s);
    QFile moveSource(root.filePath(u"Move fixture.txt"_s));
    fixture(moveSource);
    drop(u"F1-move"_s, {QUrl::fromLocalFile(moveSource.fileName())}, QUrl::fromLocalFile(root.filePath(u"Move"_s)), u"Move Here"_s);
    verify(!QFileInfo::exists(moveSource.fileName()) && QFileInfo::exists(root.filePath(u"Move/Move fixture.txt"_s)),
           u"F1 native Move Here moves the temporary file"_s);

    drop(u"F1-remote-source"_s, {QUrl(u"sftp://example.invalid/file.txt"_s)}, destination, u"Cancel"_s);
    app.setProperty(WinixExplorer::ContextMenu::enabledProperty, false);
    drop(u"F1-disabled"_s, {source}, destination, u"Cancel"_s);
    app.setProperty(WinixExplorer::ContextMenu::enabledProperty, true);
    qInfo() << "Failures" << failures.size();
    return failures.isEmpty() ? 0 : 1;
}
