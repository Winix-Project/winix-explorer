# Explorer Experience

Explorer Experience is an optional Winix Explorer plugin for appearance and interaction, including the window status bar, default folder icon, file-item focus, Breeze scrollbars, and immediate creation followed by in-view naming.

[Feature list](FEATURES.md)

## Build and install

Build the host with the [development instructions](../docs/building.md). The plugin needs Qt 6 Widgets and Concurrent, and KDE ECM, Config, ColorScheme, GuiAddons, I18n, KIO, and WidgetsAddons development files. On Debian 13, the `libkf6kio-dev` package provides the KIO CMake targets, and `kio-extras` supplies the standard preview providers at runtime. Run from the Winix Explorer root.

```sh
cmake -S explorer-experience -B work/build-explorer-experience -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$PWD/work/install-explorer-experience" -DKDE_INSTALL_QTPLUGINDIR=plugins
cmake --build work/build-explorer-experience
cmake --install work/build-explorer-experience --component ExplorerExperience
./run-winixexplorer.sh
```

To restore the host's selection mode, selection appearance, status bar, folder icon, focus indicator, and scrollbar appearance, close Winix Explorer, remove `work/install-explorer-experience/plugins/winixexplorer/explorer-experience.so`, and reopen the application.

Settings → Winix → **Experience** includes **Create new items without a naming dialog**, checked by default. Uncheck it and use Apply/OK to restore the standard naming dialogs before creation, including Office templates, in existing windows. Cancel discards edits; Restore Defaults stages the enabled behavior. The preference is `[ExplorerExperience] CreateItemsWithoutNamingDialog` in `winixexplorerrc`. After loading the updated plugin once, changes affect the next creation without restarting. The native information button explains the choice.

Creation uses available default names, with numbers inserted before a file extension. The newly created item enters the name editor in its originating active view, independently of the regular Rename dialog preference. Escape leaves the item with its default name. Removing Explorer Experience restores the standard naming dialogs after restart. Rebuild the host and Context Menu plugin together for this feature. [Implementation and source provenance](../docs/new-item-naming.md)

## Window title bar

Settings → Winix → **Experience → Use Winix-style**, checked by default, uses a 30-logical-pixel caption with 46-pixel minimize, maximize/restore and close buttons. Dark matches the Ribbon's `#202020` top strip; System follows the desktop palette. The icon and elided window title update with the folder. Dragging and edge resizing use Qt's system move/resize requests, allowing the compositor to retain its snapping behavior. Double-click the caption to maximize/restore; right-click for the window commands. Full-screen mode hides the caption.

Uncheck the option and click Apply/OK to restore the desktop's title bar. Changes update existing windows; Cancel discards drafts and Restore Defaults stages the checked default. The key is `[ExplorerExperience] WindowsStyleTitleBar` in `winixexplorerrc`. Winix Copy has an independent checkbox on its own settings tab, also enabled by default. Native decoration colors, button placement and unavailable-button appearance remain controlled by the desktop.

The optional `org.winix.WindowTitleBar/1.0` interface attaches a window-owned controller after the host sets up its menus and Ribbon. The main Experience interface is unchanged. An absent or older module leaves native decoration intact. The controller reserves a top contents margin, retaining the original menu bar and toolbars, and restores the original margins and decoration hints when disabled. Rebuild the host and Experience together and fully reopen Explorer once; later changes apply live.

The canonical `windowtitlebartest` exercises actual main windows, native fallback, two-window Apply, draft cancellation, staged defaults, controls, maximize/restore, full screen, RTL, title changes and retained menu identity. `work/qa-titlebar-20261122/run-checks.py` retains private-profile runners for `explorer`, `ribbon`, `absent`, `settings`, `experience`, `copy` and `copy-native`. Set `WINIX_TEST_PLATFORM=wayland` for the live native session; the Copy runner queries KWin's actual decoration geometry and maximize capability. `QT_SCALE_FACTOR` supplies additional offscreen scales. No test changes the user's preferences or live operations.

## Integration

The [host adapter](../changes/additions/src/plugins/explorerexperiencehost.cpp) discovers the plugin by ID. The [interface](../changes/additions/src/plugins/explorerexperienceplugin.h) provides the status bar and file-item focus preferences and the optional [scrollbar style](src/scrollbarstyle.cpp). The host embeds the active view's status widget in the main window. At startup, Winix Explorer passes the active application style and identifies the target widgets. The plugin wraps Breeze and uses its drawing and interaction geometry.

### Dark scrollbar feedback

Settings → Winix → Experience → **Interface colors → Dark** gives the Places sidebar, file view and hosted Preview neutral gray scrollbar thumbs. Hover changes `scrollbar.thumb` (`#303030`) to `scrollbar.hover` (`#4a4a4a`) and adds **2 logical pixels** to the painted thickness (5.6 → 7.6). The expanded appearance remains during dragging, including outside the scrollbar. Disabled thumbs use `scrollbar.disabled` (`#282828`). Colors are owned by the central [Dark tokens](colors/dark-tokens.json). Both orientations use this treatment in Dark; System keeps the existing native colors and geometry. Scrollbar widget dimensions, hit regions and content layout do not change on hover. Reopen Explorer once after installing the new module; later Dark/System changes apply live.

`experience-scrollbar-test` renders both directions and orientations at 100%, 125%, 150% and 200%, checks hover, focus, disabled and dragging states, native hit geometry, non-target widgets and live mode changes. Run it and the existing color tests with private configuration and the required screenshot destination:

```sh
cmake --build work/build-explorer-experience --parallel 3
scroll_profile=$(mktemp -d /tmp/winix-scrollbars.XXXXXX)
mkdir -p "$scroll_profile/config" "$scroll_profile/data" "$scroll_profile/cache" "$scroll_profile/state" "$scroll_profile/shots"
env XDG_CONFIG_HOME="$scroll_profile/config" XDG_DATA_HOME="$scroll_profile/data" \
  XDG_CACHE_HOME="$scroll_profile/cache" XDG_STATE_HOME="$scroll_profile/state" \
  QT_QPA_PLATFORM=offscreen QT_QPA_PLATFORMTHEME=kde WINIX_COLOR_SHOTS="$scroll_profile/shots" \
  dbus-run-session -- ctest --test-dir work/build-explorer-experience --output-on-failure
```

The retained actual-panel runner is `python3 work/qa-dark-scrollbars-20261121/run-checks.py`. It opens real Places, file-view and text Preview scrollbars in a temporary profile, captures rest/hover/leave, checks full-width dragging and wheel scrolling, and switches Dark → System → Dark. Set `WINIX_TEST_SCALE=1.25` for fractional X11 scale or `WINIX_TEST_PLATFORM=wayland` for the running Wayland session. It uses the staged module under its own QA folder until installation.

### Folder tabs

Settings → Winix → Experience → **Underline active folder tab**, checked by default, keeps the native rounded folder-tab frame, removes its thick top highlight so the top is as thin as the sides, and adds a straight **1.5 logical-pixel** underline. Dark uses the Ribbon's blue accent; System follows the desktop highlight color. The Ribbon's own underline remains 2 logical pixels. Native backgrounds, hover feedback, labels, icons, close buttons, sizing, activation, reordering and detaching keep their usual behavior.

The divider below the folder-tab strip always matches the Breeze pane dividers in color and **one physical-pixel** thickness, including fractional scaling. It stays continuous under the selected tab with either setting. It is independent of the underline preference.

Apply/OK save `[ExplorerExperience] UnderlineActiveFolderTab` in `winixexplorerrc` and repaint existing windows immediately. An absent key means enabled. Cancel discards pending edits; Restore Defaults stages the enabled choice. Uncheck it to restore the native thick top highlight without the blue underline, while retaining the thin divider. This is entirely inside the optional Experience style; Ribbon and settings tabs are unaffected. Rebuild/install Experience and fully close/reopen Explorer once to load the new module. An absent Experience module restores native tabs on restart; the host needs no rebuild.

`experience-tab-test` checks independent divider color/geometry, all four image scales (100%, 125%, 150%, 200%), Dark/System, both text directions, native fallback, live updates, staged defaults, Cancel and persistence in a second process. It creates its own temporary profile and runs with the color and scrollbar suites in the isolated CTest recipe above. The retained real-host probe is `python3 work/qa-rounded-folder-tabs-20261122/run-checks.py stage`; set `WINIX_TEST_PLATFORM=wayland` for the native session, or use `installed` for the launcher-used module. Its private profiles and captures also exercise tab activation, reordering and closing alongside Ribbon.

The plugin embeds [folder.svg](assets/icons/folder.svg) at `:/winixexplorer/explorer-experience/folder.svg`. The host uses it for directory items, including directories with a custom icon name. Overlays and miniature previews still show when available. [Artwork attribution and license](../changes/additions/assets/icons/ATTRIBUTION.txt)

The Details pane loads the optional Checksums section for an eligible file. The form comes from KDE KIO 6.13.0 at `src/widgets/checksumswidget.ui` and uses the `kio6` translation catalog. Explorer Experience handles file changes and runs checksum calculations in the background. [Form](vendor/kio-checksums/checksumswidget.ui) · [License](vendor/kio-checksums/LICENSES/LGPL-2.0-or-later.txt)

Explorer Experience also includes a private `thumbnail` KIO worker built from the vendored KDE sources. Winix Explorer adds the worker's plugin directory after loading Explorer Experience. The worker uses the same embedded SVG for the folder background and runs the installed preview providers. Restart Winix Explorer after rebuilding the host and installing Explorer Experience. [Worker source and licenses](vendor/kio-extras-thumbnail/README.md)

## Icon selection appearance

Settings → Winix → **Experience** contains **Full item selection background**, checked by default, with contextual information. Uncheck it to restore Winix Explorer’s original selection appearance and icon tint. Apply and OK save the choice and refresh open windows, split panes and background tabs without restarting. Cancel discards pending edits; Restore Defaults stages the checked default.

Extra large (256 px), Large (96 px), Medium (48 px) and Small (16 px) icons use a continuous selection background behind the icon, wrapped name and the item's outer padding. The same behavior follows intermediate zoom levels in Icons view. Selection and hover preserve the original icon/thumbnail colors. The native theme draws the background using its active/inactive palette, including light and dark schemes. List, Details, Details Tree, Tiles and Content retain their existing drawing.

The optional `org.winix.IconSelectionStyle/1.0` extension enables this through `usesFullIconSelection()`. The plugin reads `[ExplorerExperience] FullIconSelection` from `winixexplorerrc`, defaulting to true. Each file view watches changes to that key and clears its visible icon/hover caches; current selections and file data remain intact. In `KStandardItemListWidget`, `selectionRect()` returns the whole icon-item rectangle; `updatePixmapCache()` skips icon tinting and the hover icon effect in this layout. Native item hit testing already uses that selection rectangle, so clicks in its padding select the same item. Grid spacing stays outside the item. The main Experience interface is unchanged; an absent or older plugin restores the original label highlight and icon tint. Rebuild the host and plugin and restart Winix Explorer.

Build `iconselectiontest` and `iconselectionsettingstest` for rendering, viewport and settings integration checks. The settings test covers Apply/OK/Cancel, staged defaults, persistence in a second process, failed saves, native help, and cached selected/hovered previews across split panes, a background tab and another window. Its original pre-rename runner is retained as historical evidence (retained privately); its old identities and stage/previous-plugin variants require porting before reuse. Run current integration checks from the checkout root with `python3 tools/run-audit-checks.py --output work/qa-icon-selection-current --component host --host-plugins all --filter '^iconselection(test|settingstest)$'`.

Run the paired rendering and viewport checks in isolated profiles:

```sh
cmake -S work/source -B work/build-host
cmake --build work/build-host --target winixexplorer iconselectiontest --parallel 3
QT_QPA_PLATFORM=offscreen QT_PLUGIN_PATH="$PWD/work/build-host/bin" \
  dbus-run-session -- work/build-host/bin/iconselectiontest
QT_QPA_PLATFORM=offscreen QT_PLUGIN_PATH="$PWD/work/install-explorer-experience/plugins" \
  WINIX_EXPECT_FULL_ICON_SELECTION=1 dbus-run-session -- work/build-host/bin/iconselectiontest
```

The test checks selection geometry and rendered margin/preview pixels at the four sizes with light/dark palettes, focused/unfocused views, left-to-right/right-to-left layouts and checkboxes. Actual file-view checks cover files and folders, Ctrl/Shift selection, Select All, clearing selection, keyboard navigation and the other five layouts. The historical runner (retained privately) records the original isolated absent/previous/current-plugin procedure; use the current audit runner above with `--host-plugins base` and `--host-plugins all` for present-day builds. Historical previous-plugin/staging binaries are not retained. Set `WINIX_ICON_SELECTION_SHOTS` to a directory when invoking the test directly to save captures.

## Inline rename appearance

With Interface colors set to **Dark**, renaming a single file or folder keeps its existing selection background in all six layouts. The name editor has a one-logical-pixel square white border and blue (`#0078d7`) text selection with white letters, including wrapped names. These colors belong to the central `rename.border`, `rename.selection` and `rename.selectedText` tokens. **System** and an absent Experience provider keep the original native editor and selection drawing. Switching modes refreshes an open editor without replacing its text or selection. The Full item selection background preference continues to control icon-selection geometry; the rename style adds no setting.

In Dark icon view, the editor keeps the name label's width. Words that exceed it wrap inside the field, and its height follows the actual text lines, including shrinking when the name is shortened. One-line and two-line names have no extra blank line. The height remains bounded by the available view space. Other layouts, System, and an absent provider retain their native sizing behavior.

The host's canonical `renamestyletest` covers real file/folder renames, all layouts, four icon sizes, both layout directions, rendered selection/frame/text pixels, native fallback, extension retention, Enter/Escape and a live mode switch. Its icon-geometry matrix checks one-line, two-line and long names at four icon sizes in both layout directions, repeated insert/type/shorten cycles, Arabic text, fixed width, and the absence of blank lines or hidden text. Run with private XDG configuration and D-Bus, set `WINIX_COLOR_CONFIG` to a temporary appearance file, and use `WINIX_RENAME_PROVIDER=1` plus `QT_PLUGIN_PATH` pointing to the built Experience module. Omit both for the absent-provider control. `WINIX_RENAME_SHOTS` optionally captures the view, editor and selection layer. The retained `work/qa-dark-rename-20261121/run-checks.py` supplies this isolation and also runs creation and appearance regressions.

## Selection mode policy

Settings → Winix → **Experience** contains **Disable Selection Mode**, checked by default, and the same circular information button used by Winix Preview. Keep it checked to suppress Selection Mode, or uncheck it to restore the native mode. Apply and OK save the choice; Cancel discards edits, and Restore Defaults stages the checked default.

Explorer Experience implements the optional `org.winix.SelectionModePolicy/1.0` interface. `allowsSelectionMode()` reads the inverse of `[ExplorerExperience] DisableSelectionMode` in `winixexplorerrc`, defaulting to disabled. The host rejects all entry requests in `WinixExplorerViewContainer::setSelectionModeEnabled()`, hides both selection-mode actions, and disables commands requiring a selection when none exists. Commands with a current-directory fallback, including Properties and Add to Places, retain that behavior. The host retains Winix Explorer's selection mode when this policy interface is absent, including with an older Experience plugin. The primary plugin interface is unchanged. The independent `org.winix.ExperienceSettings/1.0` extension supplies this settings page; it is absent with older plugins or without Experience. KConfig notifications update every open window, tab and split pane, dismissing existing selection and paste bars when disabled. Restart once after updating the host and plugin; later checkbox changes apply immediately.

Build `selectionmodepolicytest` in the host, then run the paired integration checks from the project root in isolated profiles:

```sh
QT_QPA_PLATFORM=offscreen QT_PLUGIN_PATH="$PWD/work/build-host/bin" WINIX_EXPECT_SELECTION_MODE=1 \
  dbus-run-session -- work/build-host/bin/selectionmodepolicytest
QT_QPA_PLATFORM=offscreen QT_PLUGIN_PATH="$PWD/work/install-explorer-experience/plugins" WINIX_EXPECT_SELECTION_MODE=0 \
  dbus-run-session -- work/build-host/bin/selectionmodepolicytest
```

The test uses Qt's test configuration paths and a temporary fixture directory. It covers empty-selection shortcuts, all command-specific entry requests, the touch request signal, action visibility and enabled state, and real copy/cut clipboard contents for selected files.

## Alt + double-click Properties

Hold **Alt** and double-click a file or folder with the **left mouse button** to open its native KDE Properties dialog. The dialog belongs to the clicked item, including when several items were selected. This works in Icons, List, Details, Details Tree, Tiles and Content, with either single-click or double-click activation. Under single-click activation, Alt+single-click is reserved for this gesture and does not open the item. The final mouse release cannot activate the item after the properties dialog opens.

The **Open Properties with Alt + double-click** checkbox on the **Experience** settings page is checked by default. Apply/OK save `[ExplorerExperience] AltDoubleClickProperties` in `winixexplorerrc`; Cancel discards the draft and Restore Defaults stages the enabled state. Its native information button explains the gesture and single-click behavior. Unchecking it restores Winix Explorer’s usual click handling without changing the Properties command or keyboard shortcut. Changes apply immediately to every existing window, tab and split pane through KConfig notifications, and new views read the saved value.

The optional `org.winix.ItemActivationPolicy/1.0` extension returns the saved preference from `usesAltDoubleClickForProperties()`. The host enables the behavior on file-view controllers; other controller users, an absent plugin, and older plugins retain their existing behavior. The main Explorer Experience interface is unchanged. Additional Ctrl/Shift modifiers, selection toggles, expansion arrows and background clicks do not request item properties. Rebuild the host and plugin and restart Winix Explorer once after updating. Subsequent checkbox changes apply immediately.

Build `altdoubleclicktest` and run the paired checks in isolated profiles:

```sh
QT_QPA_PLATFORM=offscreen QT_PLUGIN_PATH="$PWD/work/build-host/bin" \
  dbus-run-session -- work/build-host/bin/altdoubleclicktest
QT_QPA_PLATFORM=offscreen QT_PLUGIN_PATH="$PWD/work/install-explorer-experience/plugins" WINIX_EXPECT_ALT_PROPERTIES=1 \
  dbus-run-session -- work/build-host/bin/altdoubleclicktest
```

The test uses temporary files and Qt test configuration paths. It sends mouse events through the actual file-view viewport, verifies the native dialog URL and one-item contents in every layout and activation setting, checks ordinary activation and other gestures, and never launches the fixture files in an external application.

## Copy and paste in the same folder

Settings → Winix → **Experience** offers **Automatically name copies in the same folder**, checked by default. Uncheck it and click Apply or OK to restore Winix Explorer’s native rename dialog for same-folder pastes. Cancel discards pending edits, and Restore Defaults stages the checked default. The saved key is `[ExplorerExperience] AutoNameSameFolderCopies` in `winixexplorerrc`; an absent key means enabled. Every new paste job reads the current choice, including in other already-open windows. Existing transfers retain the behavior with which they started.

With Experience loaded and this option enabled, copying file/folder URLs and pasting into their existing parent creates independent copies without a rename/conflict dialog. The optional `org.winix.SameFolderPaste/1.0` interface installs a per-copy-job KIO conflict handler. [Host hook](../docs/reassemble.md) · [Provider](src/samefolderpaste.cpp). Restart Winix Explorer after rebuilding the host and installing the updated plugin. Removing the plugin, or using an older plugin without this interface, restores native paste behavior.

The English Windows Shell naming policy is `report.txt` → `report - Copy.txt` → `report - Copy (2).txt`, choosing the first available candidate on each paste. Folders append the marker to the full name, including dots. Files preserve the last extension: `archive.tar.gz` → `archive.tar - Copy.gz`. Copying `report - Copy.txt` produces `report - Copy - Copy.txt`. On a subsequent collision, Shell increments the first parenthesized integer already present in the stem; thus copying `report - Copy (2).txt` repeatedly produces `report - Copy (2) - Copy.txt`, then `report - Copy (3) - Copy.txt`. Leading-dot names follow Shell's last-extension rule too: `.env` → ` - Copy.env`; `.config.json` → `.config - Copy.json`. The literal English `Copy` marker is deliberate and independent of the UI language.

Microsoft documents [collision renaming and extension preservation](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ifileoperation-setoperationflags), but no complete official Explorer naming algorithm was found. The details above were additionally measured through native `SHFileOperationW` in the running local Windows 11 guest, using temporary fixtures and command-only guest access. Probe and captured names (retained privately). This verifies Shell behavior on that guest, not every Explorer version, customization, locale, path-length limit or filesystem.

The host still calls `KIO::paste`. Its original CopyJob owns transfers, progress, cancellation, errors, selection updates and the single undo record for the paste. The handler only answers conflicts for the original clipboard items whose parent equals the paste destination, including normalized URLs and local directory symlink aliases. Children inside copied folders keep their names. Existing local names (including broken symlinks) are skipped before proposing a destination. Active jobs reserve generated names within the process, keeping concurrent pastes separate even before workers create the files; reservations are released with the job delegate. KIO receives ordinary rename responses without an Overwrite flag and retains its normal conflict checks, including remote conflicts. Other-directory conflicts, including foreign items in a mixed-source clipboard, delegate to the native KDE handler. Cut/move, drag/drop, Duplicate, and non-URL clipboard data do not opt into this policy.

Build `samefolderpastetest` and install the updated Experience module, then run the current isolated matrix from the project root:

```sh
python3 tools/run-audit-checks.py --component host --filter '^samefolderpastetest$' --output work/qa-checks/paste-native
python3 tools/run-audit-checks.py --component host --host-plugins all --filter '^samefolderpastetest$' --output work/qa-checks/paste-experience
```

The current runner uses temporary profiles and a private D-Bus session for the native and all-plugin cases. Historical comparison evidence also includes the saved older plugin and Experience alone. It covers actual paste-action dispatch, Windows names, files/folders and batches, selection and undo, occupied-name gaps and file/folder collisions, concurrent pastes, symlinks, mixed-source and cross-directory conflicts, Cut and raw text. Live remote workers and filesystem-specific maximum names are not covered by these local fixtures.

## Experience settings verification

Build host targets `winixexplorer`, `experiencesettingstest` and `selectionmodepolicytest`. The settings test covers the optional page, the checked default, contextual help, light/dark appearance, both layout directions, Apply/OK/Cancel/Defaults, persistence in a new process, a read-only configuration file, and live updates in split panes, a background tab and another window. For an isolated run, use the QA runner documented in the development log. Direct CTest runs use Qt's test configuration paths and expect the Experience settings provider to be absent. Plugin-enabled runs set `WINIX_EXPECT_EXPERIENCE_SETTINGS=1`; a dedicated temporary XDG profile can set `WINIX_EXPERIENCE_TEST_PROFILE=1` to avoid sharing Qt's global test paths with other test processes.


Build `samefolderpastesettingtest` to verify the copy-naming preference. The retained runner uses private XDG profiles and tests its default/help, Apply/OK/Cancel/Defaults, saved unchecked state in a fresh process, live paste behavior in two windows, read-only save failures, unrelated settings and cross-directory conflicts:

```sh
cmake --build work/build-host --target samefolderpastesettingtest --parallel 3
python3 tools/run-audit-checks.py --component host --filter '^samefolderpastesettingtest$' --output work/qa-checks/paste-settings-native
python3 tools/run-audit-checks.py --component host --host-plugins all --filter '^samefolderpastesettingtest$' --output work/qa-checks/paste-settings-experience
```

## Interface colors

Settings → Winix → Experience → **Interface colors** offers **Dark** (default, captured product palette) and **System** (native desktop colors). The setting applies to backgrounds, text and controls across Explorer, Ribbon, custom context menus, This PC, Preview and Copy. See [the color integration guide](../docs/interface-colors.md) for the source of truth, SDK, native fallbacks and addon development rules.

Dark file items use hover `#343434` with a `#333333` edge, and selection `#505050` with an edge of the same color, so selected items have no contrasting border. Hovering a selected item retains this uniform background. The central `item.hover`, `item.hoverBorder`, `item.selected` and `item.selectedBorder` tokens own these values. Existing selection bounds, full-icon selection preference, text/icon rendering and hover fade remain in use across file layouts. System and a missing Experience provider use the original native item rendering. Rebuild the host and Experience together when adding this rendering path; subsequent color-token adjustments require rebuilding Experience only. Fully reopen Explorer once after installation.

## Checksum reader validation

Checksum calculation is separated from the widget in `src/checksumcalculation.cpp`. On Unix it opens the file with nonblocking/no-follow flags and validates the opened inode as a regular file before reading. A path replaced by a symlink, FIFO or device is rejected. Existing asynchronous calculation and cancellation behavior is retained. `experience-checksums` exercises binary/empty files, replacement paths and cancellation; run it through the isolated suite runner or CTest. The color runtime test now creates its own private XDG profile even when invoked directly.
