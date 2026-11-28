# Context Menu

Context Menu is an optional Winix Explorer plugin. It applies a classic File Explorer appearance to context menus and submenus and reorders reviewed commands using the menu inventory. The terminal's own menu and the window manager's title-bar menu are excluded.

Every live command uses ordinary text, including optional and third-party actions. Disabled actions use the disabled foreground and all separators are thin. The layout engine only arranges existing actions; it has no comparison categories, unavailable-command injection, or alternate coloring mode. Original QAction objects, callbacks, shortcuts, icons and enabled/checked state are retained. In item menus, **Open With** lists the default application first under its own name, followed by the remaining associated applications and **Other Application…**. The root **Open** command keeps its native callback; its named submenu entry forwards to that same action. Folder applications include Winix Explorer when associated, including when it is the default. With no explicit default, KIO’s association preference order is retained; with no associations, the native application chooser remains available. Configured labels are applied to the real action while its popup is open, so accessibility exposes the same name, and restored afterward.

Tabs, bars and dialogs (D1–D13 and E1–E8), including their submenus, retain their native labels, command order and separator groups with normal text colors. They use the same shared appearance without command icons; Windows comparison placeholders and thick review dividers are omitted. Password-field clipboard restrictions and numeric-field validation remain native.

The drop menu (F1) explains desktop shortcuts and filesystem symbolic links in tooltips. It offers **Create shortcut here** for local files and folders dropped into a writable local directory while Context Menu is enabled. It uses the same `.desktop` link helper as the item menus, keeps the source and clipboard intact, and chooses a new filename on collisions. **Link Here** retains KIO's filesystem-link behavior. All drop commands use normal text and thin separators, with Cancel last. This host hook is included in the [consolidated reconstruction recipe](../docs/reassemble.md); no separate topic-patch sequence is needed.

Hosted WinixExplorerPart menus (F2) and their submenus use the shared appearance with normal text and thin separators. Preserve the host's actions, labels, order, groups, state and callbacks. Hide all command icons in F2, including application icons that other surfaces may display; retain check/radio indicators and submenu arrows. The host determines the number and availability of commands.

C1–C10 use ordinary palette text and thin separators. C4/C6 use Recycle Bin and Delete Permanently consistently with A; C5 uses Open in KDE Partition Manager and groups device management before mount/unmount/eject. Show This PC and Show Network in C1/C2 are native checkboxes using the existing persistent Places bookmark visibility. They stay hidden even while their location is active; Show All Entries temporarily reveals hidden entries. Showing a root also reveals its containing section, while preserving other bookmarks’ individual hidden flags. Show This PC is unavailable when its optional component is absent. Places entries, Trash and devices start with the native Open command; device opening retains the original setup/activation path. C3 Pin to Start creates a real, named native favorite with the clicked artwork and a stable password-free target when Plasma services and the location are supported. This host action works without the This PC plugin. C11 remains excluded.

The two Ribbon toolbar toggles in D8 are named Ribbon Tabs and Ribbon Commands. Native D/E/F2 ordering and callbacks are retained.

Arabic translations for custom menu labels are installed with the ContextMenu component under `share/locale/ar/LC_MESSAGES`. The launcher and integration runner include that prefix in `XDG_DATA_DIRS`; standard installations use KDE’s normal locale lookup. Install Debian’s `gettext` package for the required `msgfmt` build tool. Refresh the translator template with `podir=/path/to/output sh context-menu/Messages.sh` from the project root; this additionally uses `xgettext`. Native KDE and Qt labels continue to use their own catalogs.

## Build and load

Reconstruct the host with the [host patch](../docs/reassemble.md) and build it as usual. From the Winix Explorer root, build and stage the optional plugin.

```sh
cmake -S context-menu -B work/build-context-menu \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$PWD/work/install-context-menu" \
  -DKDE_INSTALL_QTPLUGINDIR=plugins
cmake --build work/build-context-menu
cmake --install work/build-context-menu --component ContextMenu
./run-winixexplorer.sh
```

Add `-DCMAKE_PREFIX_PATH="$PWD/work/local-deps/debian/usr"` when using the project's local Debian development dependencies. The host accepts the plugin through its Qt plugin directories. To remove it from the staged development environment, remove `work/install-context-menu/plugins/winixexplorer/context-menu.so` and restart the application. The host loads This PC, Ribbon and Winix Preview independently.

## Review

- [Inventory and design](DESIGN-DRAFT.md)
- [Visual review](VISUAL-REVIEW.md)
- [Command review](COMMAND-REVIEW.md)

The integration probe uses the Unix Makefiles host build configured with `BUILD_TESTING=ON`. It opens menus, checks actual command labels and accessibility, captures the popup and activates selected actions through Qt. It creates disposable HOME/XDG directories and a private D-Bus session for each palette. This PC scenarios are available when that plugin is supplied. The palette checks cover native system colors without the optional Experience provider; shared Winix colors have separate Experience tests.

```sh
dbus-run-session -- python3 context-menu/tests/run-integration.py \
  work/build-host work/qa-context-menu/integration \
  work/install-context-menu/plugins work/install-this-pc/plugins
```

Set `WINIX_C_PANELS_ONLY=1` for the focused C-panel scenarios. Run them on an isolated D-Bus session: they register private desktop-favorite endpoints, use temporary profiles and verify local, remote and virtual pins without modifying the real user's favorites. Set `WINIX_QA_NO_THISPC=1` only when the supplied plugin paths intentionally omit This PC.

Set `WINIX_PLACES_VISIBILITY_ONLY=1` to run three fresh processes per palette with one isolated profile: hide the roots, verify hidden-state persistence and show them, then verify shown-state persistence. The probe also checks both menus, active-root hiding, temporary Show All behavior, unrelated explicit pins and an absent This PC component.

Set `WINIX_MENU_LAYOUT_ONLY=1` for action identity/restoration, accessibility, unknown actions, split destinations, drop explanations and named toolbar checks. Add `WINIX_MENU_LANGUAGE=ar` to exercise the installed Arabic catalog with application-wide right-to-left layout. The recorder checks neutral enabled/disabled text on fully visible rows, thin separators and non-empty accessible command names for every captured styled menu. Native scrolling can clip rows near a screen edge. Use `WINIX_HOSTED_MENUS_ONLY=1` for the real WinixExplorerPart host/submenu callbacks and rendered-icon checks, or `WINIX_DROP_MENUS_ONLY=1` for actual local drop operations and shortcut collisions.

Set `WINIX_MENU_REMOVAL_ONLY=1` for the native deletion, Move to Recycle Bin and Restore scenarios, including recent/search/timeline menus, folders, multiple selections and symbolic links. The probe observes the actual KIO operation and checks its successful result before navigating to the Recycle Bin or starting the next scenario. It also waits for the Recycle Bin listing, checks restored contents and link targets, and checks that restored entries disappear from the view. Each asynchronous operation has a bounded 15-second deadline; file disappearance alone does not count as completion. The observer forwards registration to the native job tracker, preserving progress and error handling. Package-validation outputs can be replaced when rerunning into the same artifact directory.

With Explorer Experience installed and **Create new items without a naming dialog** enabled in its settings (the default), New document commands (including the bundled Office templates) create a uniquely named default item and immediately edit its basename in the file view. Without that optional naming capability, the filename dialog remains. [Creation behavior and source provenance](../docs/new-item-naming.md).

Focused application-order and real-launch regression checks use disposable XDG profiles and fixture applications:

```sh
python3 context-menu/tests/run-openwith.py work/qa-openwith-default
QT_QPA_PLATFORM=wayland python3 context-menu/tests/run-openwith.py work/qa-openwith-default-wayland multi folder
```
