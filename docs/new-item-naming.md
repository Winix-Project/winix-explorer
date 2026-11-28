# Immediate creation and in-view naming

Explorer Experience enables immediate creation for directories and ordinary file/directory templates by default. Settings → **Experience** → **Create new items without a naming dialog** controls the behavior. Unchecking it and choosing Apply/OK restores the original name dialogs before creation, including the Context Menu Office templates. Cancel discards edits and Restore Defaults stages the enabled state. The `[ExplorerExperience] CreateItemsWithoutNamingDialog` key defaults to `true` in the active profile’s `winixexplorerrc`; the plugin reads it for each new creation, so saved changes apply to existing windows without restarting. The settings page keeps unsaved edits separate and retains the saved policy if writing fails. New actions in the keyboard, menu and Ribbon share `WinixExplorerNewFileMenu`. The Context Menu plugin's bundled Office actions call its `createFileFromTemplate` Qt slot through the menu's `QObject` property. No optional plugin links to host implementation symbols.

Names start at `New folder`, `New Text Document.txt`, or the document template's suggested name. Conflicts use ` (1)`, ` (2)`, etc. before the extension. Known compound extensions such as `.tar.gz` stay together. A translated template label is sanitized to a single filename. Existing items are retained. Candidate names are reserved across this process's menus while asynchronous KIO jobs run. Conflict errors reported by a protocol worker advance to the next candidate; the jobs request no overwrite. This uses the protocol worker's ordinary conflict guarantees and does not add a filesystem transaction across external applications.

KIO creates directories, streams file-template contents in 64 KiB chunks, and copies directory templates. It retains responsibility for protocol access, default permissions, notifications and Undo. New file writes get their creation timestamp and are recorded as Put operations. Errors go through Winix Explorer's existing error signal. Symlink targets and URL/application/device properties still use the standard dialogs where more than a name is required.

After success, an origin-scoped signal asks the active view to name the new item. The view waits for model insertion, selects and scrolls to the actual URL, and opens its inline editor even when ordinary Rename is configured to use a dialog. The existing filename editor selects the basename while keeping the real extension visible. Enter applies the normal rename operation. Escape keeps the item under its available default name. Navigation, another window, an inactive pane or a child folder not displayed in the view does not receive a name editor.

`NewItemNaming/1.0` is a separate optional interface. An absent or older Explorer Experience plugin retains standard filename dialogs. Build the host, Explorer Experience and Context Menu together, then restart Winix Explorer. The main Explorer Experience interface remains at 3.0.

## Source provenance and updating KDE

The canonical `changes/additions/src/winixexplorernewfilemenu.cpp` and `.h` adapt KDE KIO **6.13.0**, `src/filewidgets/knewfilemenu.cpp` and `.h`. They retain their original copyright and **LGPL-2.0-only OR LGPL-3.0-only** license identifiers. The archive is `work/downloads/kf6-kio_6.13.0.orig.tar.xz`, SHA-256 `431552d0b740f357c4db7de2e28dcf0ec28e2bfb041a042da5708ae26ec2a203`. The two required path helpers are extracted from that release's `src/utils_p.h`, retaining **LGPL-2.0-or-later** provenance in `newfilemenuutils_p.h`.

KIO's public menu API has no hook to bypass only its name dialog. The project therefore keeps this small source component locally, rather than altering the installed KIO library or relying on private layouts or translated action-label matching. The local class is renamed `WinixExplorerNewFileMenu`, exported through the host, uses the `kio6` translation domain and the existing KIO template resources, and retains the standard template discovery, directory watching, MIME filtering and specialized dialogs. Its constructor connects the Winix Explorer observer and its error handler emits Winix Explorer's error signal. Menu refresh resets the cached first-template pointer before rebuilding actions.

The new hooks before the directory/ordinary-template name dialogs call `DefaultItemCreation`; that helper and the origin-scoped view integration are project code. The canonical additions overwrite the original small Winix Explorer wrapper during reconstruction. The consolidated host patch includes the menu types, origin handling, new-item observer, shared inline-editor entry point and test target. Follow the current [source reconstruction recipe](reassemble.md); the former separate topic patch is no longer required.

When updating KIO, compare the local menu against the two original files, port upstream template/dialog fixes and the path helpers, retain the project creation hooks and error/observer integration, and run the suite below with the plugin absent and present. No additional build dependency is introduced.

## Verification

Build `winixexplorer` and `inlinecreationtest` in the host tree, and rebuild Explorer Experience and Context Menu. Run the current suite in isolated profiles with the supported audit runner:

```sh
cmake --build work/build-host --target winixexplorer inlinecreationtest --parallel 4
python3 tools/run-audit-checks.py --output work/qa-inline-creation-base \
  --component host --host-plugins base --filter '^inlinecreationtest$'
python3 tools/run-audit-checks.py --output work/qa-inline-creation-all \
  --component host --host-plugins all --filter '^inlinecreationtest$'
```

The suite exercises native fallback, six layouts with filename extensions both hidden and shown, the separate regular-Rename preference, default-name collisions, preserved existing contents, basename selection, Enter/Escape, template contents, compound extensions, concurrent menus, native Undo and recovery after a source error. With Context Menu present it invokes the actual HTML and three bundled Office template actions. Original captures, result logs and the pre-rename runner (retained privately) are retained as historical evidence; that runner's old identities and reconstruction script require porting before reuse. Live remote protocols and distribution packaging require separate validation.
