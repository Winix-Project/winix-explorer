# Winix Explorer — Features

Winix Explorer combines KDE Dolphin's file-management capabilities with a Windows 10 File Explorer-inspired interface and workflow. It runs alongside Dolphin with its own application identity and settings.

## Familiar interface and navigation

- **Explorer-style appearance:** a compact window title bar, yellow folders, recognizable drive icons, classic context menus and coordinated controls throughout the application.
- **Dark or System colors:** use Winix's coordinated Dark appearance or follow your desktop palette. Changes apply across the file manager and its included components.
- **Refined visual feedback:** clear selection and hover states, a translucent selection rectangle, slim scrollbars, subtle pane dividers and an optional underline for the active folder tab.
- **Flexible navigation:** use tabs, detachable windows, split view, an optional embedded terminal and editable breadcrumbs. Restore tabs between sessions, follow location history, resize search and choose whether This PC and Root prefix the path.
- **An organized sidebar:** pin folders, drives and remote locations; show, hide or collapse sections independently. Collapsed states are remembered, and hidden entries can be revealed again.
- **Desktop-aware controls:** native window movement, resizing and snapping, keyboard navigation, right-to-left layouts and display scaling. Restore the desktop title bar or native appearance preferences where offered.

## A customizable command Ribbon

- **Everyday tools in one place:** Home, Share, View and File organize clipboard operations, creation, opening, selection, display options and settings. Computer appears in This PC; Search Tools exposes the working search controls.
- **Make it your own:** add, remove and reorder available tools, or create, rename and delete custom tabs. Apply changes to open windows, save the layout or restore its defaults.
- **Adaptable presentation:** collapse the command area, control Ribbon visibility and keep complete buttons readable as the window narrows. The classic toolbar remains available without the Ribbon component.

## Views, columns and organization

- **Choose a layout:** extra large, large, medium or small icons; List; Explorer-style Details; expandable Details Tree; Tiles; or Content. Zoom and display preferences are remembered for the appropriate layout and folder.
- **Practical Details tables:** resize, reorder and fit columns, including moving Name. Both Details layouts share their table interactions while retaining separate column arrangements, with applicable row-density and background preferences.
- **Information that suits the task:** choose columns such as Type, Size, Permissions, Path and available date or media metadata. Control hidden files and filename extensions; Tiles and Content place relevant information beside each item.

## Independent sorting and grouping

**Group by one property and sort by another.** For example, group files by Type while sorting them by Name or Size inside each group, or group by Date modified while sorting by Name. Changing the sort criterion preserves the selected grouping criterion.

Collapse groups or turn grouping off when needed. Available criteria include names, types, extensions, sizes, dates, tags and ratings. Sort criteria remember their individual direction, with Largest First and Newest First as the corresponding initial choices.

## Everyday file operations

- **Dolphin's file-management foundation:** copy, move, rename, delete, restore and use supported Undo operations, with KDE's native conflict handling, Properties, permissions and installed service actions.
- **Create and name in place:** create folders, text documents and bundled Word, Excel and PowerPoint templates, then edit the new item's name directly in the view. Available default names avoid overwriting existing items.
- **Familiar interaction:** configurable full-item selection, optional checkboxes, Alt-double-click Properties and inline renaming. Native Selection Mode and naming dialogs can be restored through preferences.
- **Automatic duplicate names:** paste a copied file or folder into its original folder to create a separately named copy, preserving file extensions and existing items. This behavior is configurable.
- **Shortcuts and sharing:** create desktop-style shortcuts or filesystem links, use drag-and-drop choices, compress with Ark, share or email supported files, and open native folder-sharing and permission dialogs.

## Search and recent locations

- **Names, contents or both:** combine native filename and content searches, with duplicate URLs removed from the combined result. Choose the search location, save searches and reopen supported saved choices.
- **Accessible filters:** Type, Date, Rating and Tags appear as Ribbon dropdowns, with active choices clearly indicated. Metadata filters explain when indexing support is required.
- **Find the original location:** use Details results with a Path column and commands to open an item's containing folder. Recent Files, Recent Locations and available timeline views use KDE's desktop history.

## Desktop defaults and file selection

- **Your default file manager:** open folders from compatible applications with Winix Explorer, including open-containing-folder workflows from messaging apps and browsers, while keeping stock Dolphin installed.
- **An independent Meta+E shortcut:** choose whether the desktop shortcut launches Winix, independently of the default file manager.
- **Explorer in Open and Save dialogs:** use the existing Winix window and its available Ribbon, search, Preview and Details components when choosing files for compatible browsers and applications. Everyday workflows include choosing attachments in messaging apps such as Telegram, browser uploads and save-location prompts when the application follows the supported desktop integration.
- **Practical selection controls:** choose local files, mounted locations, folders or several files; use supported file-type filters, Unicode names, extension suggestions and replacement confirmation. File type and Open/Save/Cancel controls share the second footer row beneath the filename.
- **More standard applications:** optional GTK/Qt routing includes Virtual Machine Manager's local ISO and folder chooser. Its custom storage-pool browser retains its own interface.
- **Opt-in and reversible:** Configure → Winix → General groups Defaults and File dialogs, with circular information buttons. All four integration options start off; Apply/OK saves choices, and disabling restores owned settings while preserving later external changes.

Automatic downloads open a chooser only when the browser asks where to save. Custom or forced internal application pickers remain outside the supported scope. See [desktop integration and defaults](docs/desktop-integration.md) and [file-dialog coverage](docs/file-dialogs.md).

## This PC and storage

- **A central dashboard:** browse personal folders, internal and removable drives, network locations and supported encrypted volumes, with capacity, free-space and connection information where available.
- **Your preferred presentation:** choose dashboard layouts and zoom independently of ordinary folders. Add or edit folder entries, customize the This PC name and icon, and update an existing recognized desktop shortcut.
- **Virtual drive letters:** assign C: through Z: to eligible volumes, change or swap supported assignments, and remember saved letters across restarts. Letters are display preferences; Linux paths and mount points stay unchanged.
- **Native device actions:** open, mount, unmount, eject or safely remove supported storage, open a terminal, inspect Properties or launch KDE Partition Manager. Unknown USB partitions have relevant management and information commands.
- **Encrypted storage:** recognize native encryption states and register existing VeraCrypt or TrueCrypt containers and drives. Unlock into the intended tab or window, inspect Properties and lock the volume again; stable pins remain useful while locked.
- **Network locations and drives:** browse supported SMB/SFTP locations and mounted shares, manage supported saved connections, edit names or connection settings, copy password-free addresses and resolve local paths when available.
- **Places and Start favorites:** pin supported folders, drives and remote locations with their displayed names and artwork. Encrypted-volume pins identify the registration rather than a temporary mount path.

## Details, checksums and Recycle Bin

- **Useful side panes:** inspect selected-item properties in collapsible Details sections, or switch to Preview while preserving the selection and dock position. A compact status bar summarizes the active folder or selection and can show free space.
- **Checksum tools:** calculate and copy MD5, SHA-1, SHA-256 or SHA-512 values for eligible files, or paste an expected checksum to compare it in the background.
- **Clear removal choices:** Move to Recycle Bin and Delete Permanently remain distinct. Restore items through native KDE handling, manage bin settings, and use deletion dates for its Details columns, sorting and grouping.

## Winix Preview

Winix Preview is an official Explorer component, available in Quick Preview on F8 and as a standalone viewer. Supported content includes:

- **Documents and presentations:** PDF, DOC/DOCX and static PPT/PPTX previews with scrolling, fit and zoom. Visible pages and slides take priority as you browse.
- **Spreadsheets:** read-only XLS/XLSX grids with worksheet tabs, scrolling, basic formatting, cached formula values and supported right-to-left sheet direction.
- **Images:** supported raster and vector formats, including additional installed readers, multi-page images where supported, and configurable backgrounds for transparency.
- **Text and code:** readable text, syntax highlighting, selection and copying, block navigation for large files, plus formatted Markdown and its source view.
- **Books and other files:** EPUB chapter text, comic archive pages, archive listings, font specimens and a hexadecimal fallback for binary content.
- **Audio and video:** playback, pause and supported seeking, cover art, optional autoplay, single-frame video previews and scrollable frame sequences.

Fit, pointer-centered zoom and drag-to-pan help inspect supported images and pages. Local, mounted-share and supported network files share configurable size limits; changing selection or hiding Preview cancels obsolete work. Preview settings are integrated into Explorer, and decoding runs in an isolated, resource-limited sandbox.

## Settings, companions and availability

- **Central preferences:** General groups desktop defaults and file-dialog integration; This PC, Experience, Preview and optional Copy integration retain their related Winix tabs, with Apply, Cancel, Restore Defaults and contextual help.
- **Independent companions:** optional Winix Copy integration provides supported operation-progress and logging preferences, including automatic closing and log retention. Winix Desktop remains a separate optional project.
- **Component choices:** the complete Debian package includes This PC, Ribbon, Explorer Experience, Context Menu and Winix Preview. Components can also be built separately. Packaging targets Debian 13 / Ubuntu 25.04 onward on amd64 and Fedora 41 onward on x86_64; the [README](README.md#download-and-install) records the exact historical validation range and remaining limits. New 0.1.0 Beta artifacts require their own verification.

Some actions require installed desktop components, applications, authorized system helpers or an indexing service. Preview coverage depends on installed readers and the file itself: Office previews are read-only, PowerPoint is static, and spreadsheets do not recalculate formulas or run macros. Folder Size sorting does not currently calculate complete recursive folder totals.

For further detail, see [This PC](this-pc/README.md), [Ribbon](ribbon/README.md), [Experience](explorer-experience/FEATURES.md), [Preview formats and limits](winixpreview/docs/formats.md) and [installation](docs/packaging.md).
