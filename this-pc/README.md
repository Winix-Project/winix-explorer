# This PC

This PC is an optional Winix Explorer plugin. It adds the `thispc:/` dashboard, drive letters, local and removable devices, and network locations. Winix Explorer provides the Places sidebar, the navigation controls and the versioned plugin interface. The plugin has its own build and install targets. Building the plugin requires the reconstructed Winix Explorer source for its interface and shared Places device actions.

## Build and stage on Debian 13

Use the same Qt and KDE development packages as the Winix Explorer build. Set the path below to the reconstructed source tree. Run these commands from the This PC project directory.

```sh
cmake -S . -B ../work/build-this-pc -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
  -DWINIXEXPLORER_SOURCE_DIR="$PWD/../work/source" \
  -DCMAKE_INSTALL_PREFIX="$PWD/../work/install-this-pc" -DKDE_INSTALL_QTPLUGINDIR=plugins
cmake --build ../work/build-this-pc
cmake --install ../work/build-this-pc --component ThisPc
```

If the build dependencies use a local development prefix, include it in `CMAKE_PREFIX_PATH`. The `ThisPc` install component stages two files in the plugin root:

- `winixexplorer/thispc.so` supplies the dashboard and its Places behavior.
- `kf6/kio/thispcprotocol.so` supplies the KIO metadata that places the entry in the local group.

Launch the existing Winix Explorer build with that plugin root:

```sh
QT_PLUGIN_PATH="$PWD/../work/install-this-pc/plugins${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}" \
  "$PWD/../run-winixexplorer.sh"
```

Open **This PC** from Places or set it as the startup location. To remove the staged plugin, close Winix Explorer and remove the two files above from `../work/install-this-pc/plugins/`. Restart Winix Explorer with the same command. A saved `thispc:/` startup location opens Home until the plugin is installed again. The same Winix Explorer executable works throughout.

The **This PC** sidebar menu (B12) starts with **Open**, which uses the current tab, followed by its existing new-tab, new-window and split-view actions. **Pin to Start** creates a native KDE favorite named This PC with its bundled computer icon and opens `thispc:/` through the Winix Explorer launcher; it uses the same Plasma, ActivityManager and application-cache requirements as drive favorites below. **Hide** stores the visibility of this bookmark independently of **Hide Section**. Restore it through the sidebar's **Show All Entries**, then clear **Hide** on This PC.


For system installation, use the Qt plugin directory of the target installation. On Linux the project also provides the network-mount helper and, when built with `libcryptsetup-dev`, the VeraCrypt and TrueCrypt helper. The privileged operations require a system-managed installation of their helper. The `ThisPcNetworkDrives` and `ThisPcEncryptedVolumes` components install those helpers separately. Use a system prefix with the appropriate `KDE_INSTALL_LIBEXECDIR` and the system's authorization policy.

## Dashboard layouts

The host's Settings → Winix → **This PC** tab controls the two fixed breadcrumb prefixes independently. **Show This PC at the start of the path** and **Show Root (/) at the start of the path** both default to enabled. Either or both may be hidden while browsing folders; the current location is always shown, including `/` at the filesystem root and This PC on the dashboard. The options do not change the editable address, current URL, history, native compact Places or remote roots. Apply/OK save `[This PC] ShowThisPcInBreadcrumb` and `ShowRootInBreadcrumb` in `winixexplorerrc`, Cancel discards pending edits, and Restore Defaults stages both enabled. This settings page belongs to the host and remains available without the dashboard plugin.

The Ribbon and Change View Mode menu support **Details**, **Tiles** and **Content** in This PC, alongside the existing icon sizes, List and Details Tree. Details uses the dashboard’s storage columns (Name, Capacity, Free Space, Used and Encryption) with a flat header and dense rows. Tiles shows icon cards with capacity/status; folders show their location. Content uses one full-width row per entry with capacity/status and a local path or network address. Displayed addresses omit passwords.

A new profile still opens in **Medium icons (48 px)**. Choosing another layout saves it under `[This PC] ViewMode` in `winixexplorerrc`, independently of ordinary folder layouts. The existing stored values 0–2 remain unchanged; Details, Tiles and Content append values 3–5. Zoom is saved per layout (`IconsZoom`, `DetailsZoom`, `CompactZoom`, `ExplorerDetailsZoom`, `TilesZoom`, `ContentZoom`); resetting icon zoom returns Medium to 48 px. Rebuild the host and plugin together when adding the appended layout values; the interface’s virtual methods are unchanged.

## Virtual drive letters

Drive letters are display settings in `winixexplorer-drive-lettersrc`; they do not change Linux device paths, mount points or boot configuration. The system volume starts at **C:**. Its **Change Drive Letter** command uses the same **C:** through **Z:** choices and confirmed swaps as other saved volumes. Changing the system letter frees **C:** for another drive, including automatic allocation to a newly discovered drive. Both assignments survive application and machine restarts. Existing profiles keep their other saved letters and gain the default system assignment on their next refresh.

Manual assignments remain reserved while a disk is absent. An occupied letter can be swapped only while both saved volumes are available; temporary mounts use the editable session-only letter behavior described below. The system entry still opens `/` and keeps its system identity and artwork under any chosen letter.

## Pin mounted drives

**Pin to Places** creates an explicit bookmark in the Places group independently of the native Devices listing. **Pin to Start** saves the displayed drive label (including the current drive-letter and Linux-device-name options) and the drive artwork in a hidden application launcher. Re-pinning updates that snapshot without adding a duplicate. Start requires Plasma, ActivityManager and `kbuildsycoca6` (Debian 13 package `libkf6service-bin`). The application cache refresh runs asynchronously before the native favorite is linked, so the favorite uses the same application identity as KDE's Remove action.

The development launcher forwards the desktop session's original data, config and cache directories for this Start integration. Its generated desktop entry belongs to that session's applications directory, while Places and the other development settings keep their existing development profile. Re-pin an older path-only Start favorite once to replace its folder icon or empty root label.

## Registered encrypted volumes

B9 belongs to registered VeraCrypt and TrueCrypt volumes in both states. A locked volume offers **Unlock and Open…**, **Unlock and Open in New Tab…** and **Unlock and Open in New Window…**, preserving each navigation target. **Pin to Places** and, when KDE services are available, **Pin to Start** work before and after unlocking and use ordinary palette text. Both store `thispc:/volumes/<registration-uuid>` rather than a temporary mount path. Opening that target through Winix Explorer requests the volume password when locked, then opens the mounted filesystem. Canceling returns to This PC and permits another attempt. Missing registrations and disconnected sources report an error instead of opening another device. The pins store no password. Re-pinning uses the same identity across locking, mounting and device-name changes.

**Properties** is always available for a registered volume. Before unlocking, it displays its name, encryption format, state, device/container and total encrypted capacity without asking for a password. A mounted volume adds its mount point and asynchronously retrieved used and available space. B9 omits **Remove from This PC**; removing that menu entry does not change the registration, existing pins or encryption operations. **Change Drive Letter** keeps its existing availability.

After unlocking, B9 also uses B7's terminal and available native mount/unmount, safe-removal and eject commands. It retains the actual decrypted device index. **Lock Volume** uses ordinary palette text, like the other B9 commands, and unmounts and closes the encryption mapping; it works for an already-unmounted mapping too. Properties remains last and separators remain thin. B9 has no AutoPlay, sharing/library placeholders, formatting/partition-editing command or shortcut placeholder.

Unlocking and locking require the system-owned `ThisPcEncryptedVolumes` helper described above. Native device commands depend on what KDE provides for the mapping. Stable volume targets require the host's registered-volume routing support and the matching This PC plugin; this uses an optional queued QObject method and does not extend the plugin vtable. An automatically discovered BitLocker device remains a B6/B7 entry.

## Unknown USB partitions

Unrecognised USB partitions participate in the same virtual drive-letter settings as other volumes, using their partition and hardware identities even when no filesystem UUID exists. The B8 menu preserves the three opening commands and adds, in order, **Manage with KDE Partition Manager…**, **Change Drive Letter**, **Safely Remove**, and **Properties**, with ordinary menu foreground and no Mount command.

Management is available when `partitionmanager` and its desktop entry are installed (Debian package `partitionmanager`). It launches `partitionmanager --device <parent-disk>`; operations are selected and applied inside that application. Safe removal is available only when UDisks reports `CanPowerOff` for the actual parent drive. It calls UDisks `Drive.PowerOff`, reports failures and never forces an unmount. Properties reads the device path, parent disk, capacity, partition number/UUID and partition-table type from UDisks. Commands revalidate the stable partition source before launching management, removal or properties, so a missing, changed or busy partition is rejected.

## Network location menus

B10 and B11 share opening/terminal, copying, Places/Start pinning, editing, connection operations, virtual letter and Properties groups. All implemented commands use ordinary palette foreground; no unavailable red placeholders are inserted.

Both provide **Copy Network Address**, **Copy Local Path**, **Pin to Places** and **Pin to Start**. Both pins save the actual network artwork displayed by the This PC row. Their PNG cache names include the image content hash, and re-pinning refreshes the label and artwork without adding another favorite identity. Network addresses and native favorites omit passwords. Remote Start favorites are named application launchers, use the existing Winix Explorer launch command and integrate with Plasma's native favorites. They require Plasma, ActivityManager and `kbuildsycoca6`. Opening a network favorite uses KIO authentication rather than the original system mount options.

**Pin to Places** puts the bookmark in Winix Explorer's **Places** group, preserving its actual SMB/SFTP URL. The bookmark metadata `WinixExplorerPinnedToPlaces` and the host sidebar's effective grouping control sorting, section visibility and hiding; hiding Remote does not hide these pins. Unpinned remote locations keep their normal Remote group. This behavior uses the public KF6 Bookmarks APIs (`KF6Bookmarks` is an explicit build dependency) and the [consolidated host patch](../docs/reassemble.md); the distribution's KIO library and grouping in other applications are unchanged. Existing pins can be refreshed by re-pinning.

Network authentication still requires the server account's credentials. The local development example uses a separate Samba account and share; its credentials are kept only in the private runtime file `~/.local/share/winixexplorer-dev/network-demo/credentials.txt` (mode 0600), never in generated launchers or public project documentation. A username-only URL does not imply that KIO Fuse has a cached password.

B10's **Copy Local Path** and **Open in Terminal** resolve the share through KIO Fuse (Debian package `kio-fuse`). A successful response must point at an existing absolute local directory. Copying changes the clipboard only after validation. If the daemon returns CannotMount, a native KIO StatJob with an application UI delegate checks access and permits normal authentication, then retries Fuse once. Persistent denial or unavailable paths produce an actionable error and do not copy a fabricated path or open Home. Authentication and server permissions still apply; these commands never bypass them. B11 uses its existing mount path directly and omits local copying/terminal while unmounted.

B10's **Edit Network Shortcut…** edits its saved user remoteview name and URL, preserving identity, unrelated metadata and existing credentials during a name-only edit. Newly entered addresses containing a password are rejected so the editor does not introduce plaintext secrets into shortcut files; authenticate through KIO when opening the location. Its Properties shows name, password-free address and protocol.

B11's **Edit Network Drive…** edits only its displayed name. The alias is stored in the application profile under a stable hash of mount point, source and protocol, so it survives a remount without renaming the local mount directory or remote share. It works for temporary and saved drives and refreshes the dashboard, letter chooser name and subsequent pin labels. It is deliberately named for a drive, since B11 has no remoteview shortcut to edit.

Saved fstab and standalone local systemd drives additionally provide **Edit Connection Settings…**. It changes only a same-protocol source, preserving the mount point, filesystem, options and credential-file references. Saving requires the trusted system helper and Polkit; a busy ordinary unmount or changed definition refuses the edit. Connect again after a changed source is saved. URL passwords, explicit ports, query/fragment components, drop-ins and unsafe unmount settings are not supported by this editor. Source changes create a new drive identity and use normal letter allocation.

B11 **Change Drive Letter** also supports temporary mounts. Its assignment is stored only in the existing boot/mount-namespace runtime file and released when that mount disappears; it does not alter Linux paths or create a permanent reservation. Temporary mounts may choose unused letters or swap with another temporary mount. Saved and temporary assignments are not swapped, and offline devices' remembered letters remain available. All updates use the shared assignment lock and verify the current runtime file to reject stale cross-window writes.

B11 Properties remains available while unmounted and shows its display name, address, mount point, filesystem and connection state. **File Properties…** opens native file properties while mounted. Both menus retain **Disconnect** and its original behavior and explanatory tooltips: B10 removes its shortcut, saved B11 removes its definition after normal unmount, and temporary B11 only unmounts. Server files are kept.

## Code layout

The host creates the page through its versioned plugin interface. `ThisPcView` handles widget construction, layout, refresh and activation. `thispcviewmenus.cpp` owns menu construction and folder editing, `thispcviewvolumes.cpp` owns encrypted-volume dialogs, and `EntryDelegate` in `thispcitemdelegate.{h,cpp}` paints rows and capacity bars. The entry builders collect display data, and `ThisPc::Model` keeps row identity, order and capacity. `StorageActions` coordinates navigation after a device opens and owns the Places recovery path. The storage code reads folder settings, discovers devices and network mounts, allocates drive letters and runs storage operations.

## Tests

From the project root, run `python3 tools/run-audit-checks.py --component this-pc --output work/qa-checks/this-pc` for drive-letter allocation, drive pinning metadata and native launch-command parsing, network-shortcut editing, password-free copying, remote bookmark reuse, terminal mount/error handling, incremental model updates, network mount discovery and the network helper file checks (with Python 3 installed). The menu-action test uses a temporary profile and a private D-Bus session through `dbus-run-session`; it does not change desktop favorites. The Winix Explorer `thispcnavigationtest` executable covers opening the dashboard from Places, navigation history, the saved Details Tree view, all three modern layouts, the Medium default, per-layout zoom, drive activation/navigation and fallback to Home. Set `WINIX_THISPC_LAYOUT_CAPTURE_DIR` to save layout captures during `modernLayouts`. Invoke the executable directly with the staged plugin root in `QT_PLUGIN_PATH` to exercise the installed case. Run it in a separate process with that root omitted to exercise the unavailable case. The historical live-network cases in `tests/live-network-cases.cpp` are retained as a reference for migrating the network-fixture tests.
