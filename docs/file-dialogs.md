# Optional file dialogs

Winix Explorer includes an optional file chooser provider that uses `WinixExplorerMainWindow` in FileChooser mode. It instantiates the existing Explorer window, including the existing Ribbon, navigation/search, tabs, Places, Preview and Details panels. The provider and manager link the same main-window source and share application appearance initialization; no second Ribbon, search or preview implementation is maintained. The chooser adds only the caller-specific selection form, file-type/application options and Open/Save/Cancel controls.

For a user-facing overview of the separate default-manager, Meta+E and file-dialog choices, see [desktop integration](desktop-integration.md). The provider ships as a host component in the same package; activation remains optional.

In this mode, activating a file returns its path to the requesting application. It does not launch the file or browse an archive as a folder. Folder navigation remains in the existing Explorer view container. Search results retain their local paths when selected. New-window requests made through the main window stay in chooser tabs. The chooser does not save or restore the manager’s open-tab session, and does not autosave its selection form over the manager’s main-window layout.

The provider implements only `org.freedesktop.impl.portal.FileChooser`: opening one or several files, choosing folders, saving one file and choosing a destination for several suggested file names. Other desktop portal services keep their existing providers. No integration is enabled by installation.

## Enable or disable

Open Configure → Winix → General, then use the File dialogs group. Both options default to off:

- **Use Winix Explorer to choose files in compatible applications** selects the Winix file chooser provider for applications using the desktop portal, including compatible browsers.
- **Include more applications that use standard file dialogs** also enables portal routing for GTK's native chooser and Qt's native system dialogs. This needs Debian's `qt6-xdgdesktopportal-platformtheme` package. Applications using a directly embedded GTK chooser, Qt's forced internal dialog, or a custom picker remain outside the supported scope.

Apply the choice. Signing out and back in is the recommended complete refresh for all desktop launch paths, including after disabling integration. Some applications can work after being fully quit and reopened, as described for Virtual Machine Manager below. Portal providers are cached and existing processes retain their environment; the settings UI does not automatically restart the portal broker or interrupt existing portal work to apply a preference.

Apply confirms that the configuration was saved; it does not mean the running portal has reloaded it. The directly visible session note recommends signing out/back in for all applications, while the circular information buttons beside the options hold their detailed explanations. Apply shows a short saved-settings confirmation. Closing and reopening the browser alone does not restart the desktop portal. The helper's `enabled` and `toolkits` status values describe the saved choice.

If downloads show no chooser at all, check the browser's own download settings. In Brave, open `brave://settings/downloads` and enable **Ask where to save each file before downloading** when a save prompt is wanted. Automatic downloads do not request a file chooser; choosing a different portal cannot make such a prompt appear. A file upload or Save As action is a separate way to verify the selected chooser.

Chromium registers the download-location prompt as [disabled by default](https://github.com/chromium/chromium/blob/main/chrome/browser/download/download_prefs.cc). The [activation diagnosis](validation/2026-11-24-file-dialog-activation.json) records the live broker, browser and installed-service checks separately from isolated tests.

With the second option enabled, an installed Virtual Machine Manager gets a reversible user-local `virt-manager.desktop` override. It preserves the original launcher names, icon, arguments and desktop actions, and prefixes its main launch command with `/usr/bin/env GTK_USE_PORTAL=1`. Newly launched manager instances can therefore route Browse Local/ISO selection to Winix before the desktop has adopted the session-wide environment. Disable the second option to restore the prior launcher; later unrelated launcher edits are preserved while removing the Winix-owned prefix. The system application's files are not patched.

A running Virtual Machine Manager instance retains its original environment, and launching another copy normally contacts that existing instance. Use File → Quit (Ctrl+Q), then reopen it from the application menu once after enabling this integration. Its custom storage-pool/volume browser remains its own interface; Browse Local uses the standard chooser. The optional `--virt-manager` test-runner flag exercises the installed application's actual Browse Local helper for ISO selection, folder selection and cancellation without connecting to a VM.

For command-line administration as the desktop user, use `winixexplorer-filechooser-integration status`, `enable`, `enable --toolkits`, or `disable` from the installation's libexec directory. After the session has adopted the new portal configuration, `winixexplorer-filechooser-run PROGRAM [ARGUMENT ...]` can supply the optional GTK/Qt routing to a newly launched application. It passes argument boundaries directly and never interprets a shell command.

The settings helper uses the desktop XDG directories even when launched from Winix's development profile. It journals and atomically writes only user-local configuration: the desktop-specific `xdg-desktop-portal/*portals.conf`, and, when requested, its own files in `environment.d` and `plasma-workspace/env`. Disabling restores the original files when unchanged; later unrelated edits are retained and only Winix-owned assignments are removed. A different chooser selected elsewhere is preserved. Symlink configuration paths, malformed duplicate settings and unrelated pre-existing routing files are rejected.

User-local installations can stage the matching official Debian Qt portal plugin under `lib/winixexplorer/qt-portal-plugins/platformthemes`. When the system plugin is absent, the integration helper adds that private plugin root while retaining the existing `QT_PLUGIN_PATH`; disabling removes its unchanged assignment. The plugin must match the installed Qt runtime. Complete Debian installations use the declared system package dependency instead.

## Selection behavior and boundaries

The chooser supports file type filters, MIME filters, application choices, multiple selection, Unicode paths, thumbnails, hidden files, view modes, zoom, new folders and keyboard navigation. Its footer places the filename on the first row and file type plus Open/Save/Cancel on the second; application-supplied choices can add their own rows. Saving suggests the selected filter's extension when appropriate and asks before choosing an existing file for replacement. The chooser returns paths; the requesting application performs the actual read or write. Multi-file saving returns distinct destination names without overwriting existing names.

This initial provider accepts local files and mounted filesystem locations. Unmounted remote URLs such as `sftp://` and `smb://` are not returned. Access to files from sandboxed applications remains mediated by the standard portal broker and document portal; the provider does not change application sandbox permissions itself.

The service accepts requests only from the desktop portal broker, limits simultaneous requests and validates request handles, filter/choice counts and input lengths. Closing a request or losing the broker cancels pending dialogs. It has no production automatic-selection hook and refuses to run as root.

Like [KDE's provider entry point](https://github.com/KDE/xdg-desktop-portal-kde/blob/Plasma/6.3/src/xdg-desktop-portal-kde.cpp), the service disables Qt quit locks and desktop session restoration. The last KIO job finishing after a dialog closes must not terminate the long-running provider. Its activation test verifies six successive open/save cancellations retain the same process.

## Build and verification

The provider, settings page and helper scripts are built and installed with the host. The complete Debian package declares the portal and Qt routing plugin dependencies. Reconstruct the host and follow [building](building.md) or [Debian packaging](packaging.md).

The host CTest `winixchoosertest` runs the chooser, settings and broker-boundary regressions on a private session bus without service activation directories. The isolated runner additionally exercises actual GTK and Qt native dialogs through the real portal broker. With a Chromium-family test browser, it also verifies a local file input, a local download and cancellation:

```sh
python3 changes/additions/src/filechooser/tests/run-tests.py \
  --build-dir work/build-host --output-dir work/filechooser-qa \
  --browser /usr/bin/chromium
python3 -B -m unittest discover -s tests -v
```

To require the full interface checks when testing a development build, pass each existing component plugin root with `--winix-plugin-dir`, for example `work/install-ribbon/plugins`, `work/install-explorer-experience/plugins` and `work/install-winixpreview-plugin/plugins`. These checks compare the real manager/chooser Ribbon tabs and preview widget class, submit a query through the real Ribbon search box, select its result and verify cancellation/file activation. Preview rendering additionally needs a real systemd user session; isolated private-bus tests verify the panel integration only.

Native checks require Xvfb, GTK 3 Python bindings, the Qt portal platform theme and Python's `websocket` module for the browser fixture. The runner uses temporary profiles and private buses, blocks the system bus and cleans up its process group. It cannot activate the desktop's kded/BlueDevil services. Test captures and workstation logs stay in `work/`; they are not product artwork.

The [dated validation record](validation/2026-11-24-file-dialogs.json) identifies the observed build, installed-provider, native X11/Wayland and regression results, including skips and unverified cases.

The [main-window integration validation](validation/2026-11-24-file-dialog-main-window.json) records the subsequent shared-interface correction, installed-provider checks and real desktop preview rendering. Earlier validation records describe the previous standalone chooser shell.

The [Virtual Machine Manager validation](validation/2026-11-25-virt-manager-file-dialogs.json) records the installed helper, reversible launcher, real manager startup and desktop Wayland routing checks.
