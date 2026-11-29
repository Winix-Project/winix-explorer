# Desktop defaults and file selection

Winix Explorer can open folders as your default file manager, launch from Meta+E, and provide Open/Save selection for compatible browsers and applications. These are separate choices. Installing or opening Winix does not enable them automatically, and stock Dolphin can remain installed.

## Choose what Winix handles

Open Configure → Winix → General. It contains two labeled groups, Defaults and File dialogs. Each option has a circular information button; the session-refresh recommendation remains visible below the file-dialog controls.

| Group | Option | What it changes |
| --- | --- | --- |
| Defaults | Make Winix Explorer the default file manager | Folder-opening requests from compatible applications use Winix through KDE's directory association. |
| Defaults | Open Winix Explorer with Meta+E | The desktop shortcut launches Winix, independently of the folder association. |
| File dialogs | Use Winix Explorer to choose files in compatible applications | Applications using the desktop file chooser portal can show Winix for opening files, choosing folders and selecting save destinations. |
| File dialogs | Include more applications that use standard file dialogs | Routes compatible GTK/Qt native dialogs through that portal; this requires the preceding File dialogs option. |

All four options default to off. Select only the roles you want, then press Apply or OK. Opening the page and cancelling a draft leave the saved choices unchanged. Restore Defaults stages the unchecked choices; Apply/OK commits them.

Disabling an option restores its saved previous settings when Winix still owns them. Later changes made elsewhere are preserved. It does not always select Dolphin: the restored choice is the one that existed before enabling Winix. KDE System Settings → Default Applications → File manager remains an alternative for changing the folder association; that action alone does not enable Meta+E or file-dialog routing.

## Browser uploads and downloads

With file-dialog integration active, a compatible browser's upload control can use Winix to choose a file. Save As and download-location prompts can use the same interface.

Automatic downloads may save directly without requesting any chooser. To show Winix for each download in Brave, open `brave://settings/downloads` and enable **Ask where to save each file before downloading**. Other browsers have their own download-location preference. Changing the default file manager alone does not change this preference or replace an upload dialog.

The chooser uses the existing Explorer main window and its installed components: the available Ribbon, navigation/search, Preview and Details panels. It adds the requesting application's filename, file type, choices and Open/Save/Cancel controls. The compact footer puts file type and confirmation buttons on the same row. The application receives the chosen paths and performs its own upload, read or write.

## Additional applications and Virtual Machine Manager

The additional-applications option supports compatible GTK and Qt native dialogs. The complete Debian package declares the Qt portal platform-theme dependency; source installations must also supply the documented runtime requirements.

For an installed Virtual Machine Manager, this option creates a reversible user-local launcher override that supplies GTK portal routing. Use File → Quit (Ctrl+Q), then reopen the manager from the application menu once. Starting another copy while the old process remains running can simply contact that old instance, which retains its earlier environment.

The portal must also have loaded the Winix backend choice. The launcher supplies the GTK routing flag; it does not reload a cached portal broker. Use the complete session refresh below if the previous chooser remains selected.

Its Browse Local action can use Winix for local ISO files and directories. The manager's custom storage-pool/volume browser retains its own interface. No upstream manager files are patched, and this integration does not copy media to a remote hypervisor or alter VM storage configuration.

## When changes take effect

Apply confirms that settings were saved. The desktop portal can retain its previous backend choice, and already-running applications retain their launch environment.

Signing out and back in is the recommended complete refresh for all desktop launch paths, after enabling or disabling integration. Some applications only need to be fully quit and reopened; the managed Virtual Machine Manager launcher supplies its routing directly. Reopening a browser alone does not reload the desktop portal itself. The settings UI does not automatically restart KDE or the portal broker, so it does not interrupt existing portal work to apply a preference.

## Supported scope

- Portal-compatible applications and supported GTK/Qt native dialogs can use Winix; custom or forced internal pickers remain outside this integration.
- The chooser currently returns local files and mounted filesystem paths. Raw, unmounted `smb://` or `sftp://` selections are not returned.
- Opening, multiple-file selection, folder selection, saving, supported filters, Unicode names and replacement confirmation are covered. Available choices also depend on what the requesting application asks for.
- The default-file-manager setting does not redirect every application's own file-management UI.
- Qt 5 and app-specific Flatpak/Snap grants remain unverified. Debian 13 is the reference environment; the [README](../README.md#download-and-install) distinguishes the exact Debian/Ubuntu/Fedora package evidence from unverified desktops and clients.
- Recorded local builds and tests do not certify a later package or every application. The complete Debian archive needs a fresh build and release verification after these changes.

See [file-dialog implementation and administration](file-dialogs.md), [identity and runtime storage](identity.md), [testing and validation](testing.md), and [packaging](packaging.md).
