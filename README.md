# Winix Explorer

**A Linux file manager built on KDE Dolphin, with an Explorer-inspired interface and enhanced previews.**

Winix Explorer is a file manager for Linux built on KDE Dolphin, with substantial UI and UX enhancements over the official Dolphin application and a Windows Explorer-inspired interface. Browse and organize local and network files using familiar navigation, tabs, split views, a command Ribbon and classic context menus.

Integrated Winix Preview brings enhanced previews for documents, images, source code and media. A dedicated This PC page brings folders, drives and network locations together, while flexible appearance and layout settings let you shape your workspace.

**Version: 0.1.0 Beta.**

**[Download & install](#download-and-install)** · [Releases](https://github.com/Winix-Project/winix-explorer/releases)

## What you can do

- **Browse with familiar controls:** tabs, split view, editable breadcrumbs, a configurable sidebar, a command Ribbon and classic context menus.
- **Choose your view:** icons, List, Details, expandable Details Tree, Tiles and Content, with folder preferences and configurable columns.
- **Work with files:** copy, move, rename, create documents, use supported Undo operations, manage permissions and distinguish Recycle Bin removal from permanent deletion.
- **Find and inspect:** search names and contents, filter results, browse recent locations, inspect item details and calculate or compare checksums.
- **Make it your own:** choose Dark or System appearance, customize the Ribbon and adjust layouts, selection and folder preferences.

See the [feature guide](features.md) for the fuller inventory. Some features use desktop services, indexing, external applications or authorized storage helpers.

### Interface comparison

#### Before — KDE Dolphin

![KDE Dolphin folder view with its toolbar and information panel](docs/images/screenshots/dolphin-folder-view.jpg)

#### After — Winix Explorer

![Winix Explorer folder view with the command Ribbon, grouped files and navigation sidebar](docs/images/screenshots/winix-explorer-folder-view.jpg)

## Classic context menus

Everyday file actions are arranged in familiar groups, with clear labels for opening, copying, renaming, compression, Recycle Bin removal and permanent deletion. The menus retain the underlying file operations and available application integrations.

### Before — KDE Dolphin

![KDE Dolphin context menu for an image file](docs/images/screenshots/dolphin-context-menu.jpg)

### After — Winix Explorer

![Winix Explorer classic context menu with grouped file commands](docs/images/screenshots/winix-explorer-context-menu.jpg)

## Independent sorting and grouping

**Group files by one property and sort them by another.** Keep the structure that helps you browse while choosing how files are ordered inside each group.

For example:

- **Group by Type, sort by Name:** keep documents, images and other file types together, with alphabetical ordering inside each group.
- **Group by Type, sort by Size:** find the largest files within each type.
- **Group by Date modified, sort by Name:** browse date-based groups while keeping filenames easy to scan.

Changing the sort criterion does not force you to change the grouping criterion. Collapse groups you are not using, expand them when needed or turn grouping off. Available criteria include names, types, extensions, sizes, dates, tags and ratings; sort criteria remember their individual direction.

## Winix Preview

**Read and explore files directly inside Winix Explorer.** Select a file and press **F8** to open Quick Preview. Read multi-page documents, scroll through presentation slides, browse spreadsheet worksheets, zoom into images or play media while keeping your place in the folder.

Winix Preview adds interactive Word, PowerPoint and Excel viewers to the Dolphin-based file-management experience. It is included in the complete Explorer package and is also available as a standalone viewer.

### From file information to document pages

#### Before — Dolphin information panel

![KDE Dolphin showing a Word document icon and file information](docs/images/screenshots/dolphin-docx-information.jpg)

#### After — Winix Preview

![Winix Preview displaying scrollable DOCX pages inside Winix Explorer](docs/images/screenshots/winix-preview-docx.jpg)

| Files | What you can do |
| --- | --- |
| **Word — DOCX, DOC** | Read document pages with continuous scrolling, fit-to-pane and zoom. |
| **PowerPoint — PPTX, PPT** | Scroll through static slide previews, fit slides to the pane and zoom into their contents. |
| **PDF** | Read multi-page documents with continuous scrolling and on-demand page rendering. |
| **Excel — XLSX, XLS** | Switch worksheet tabs, scroll horizontally and vertically, and inspect cell values and basic formatting. |
| **Images — PNG, JPEG, WebP, GIF, BMP, TIFF, SVG and SVGZ** | Fit, zoom and pan; navigate additional pages or frames where supported. Additional readers cover formats such as **AVIF, HEIC/HEIF, PSD, camera RAW and EPS**. |
| **Markdown, text and source code** | Read formatted Markdown or its source, view syntax-highlighted code, select and copy text, and navigate large files in blocks. Examples include TXT, MD, JSON, XML, HTML, CSS, JavaScript, TypeScript, Python and C/C++. |
| **EPUB and comics — CBZ, CBR, CB7, CBT** | Read EPUB chapter text or scroll through comic image pages. |
| **Archives — ZIP, 7Z, RAR, TAR and supported compressed archives** | Inspect archive contents without extracting them. |
| **Video — MP4, MKV, WebM, MOV, AVI and other supported containers** | Play, pause and seek, or switch to a single-frame preview or scrollable frame sequence. |
| **Audio — MP3, WAV, FLAC, OGG, M4A/AAC and other supported formats** | Play, pause and seek, with embedded cover art when available. |
| **Fonts and other binary files** | Inspect a font specimen or use the hexadecimal fallback. |

Use **Ctrl + mouse wheel** to zoom around the pointer in supported image and page previews; drag to pan when zoomed in. Preview settings include media autoplay, video preview modes, image backgrounds and file-size limits. Selecting another file or hiding the pane cancels obsolete preview work.

Office previews are read-only: PowerPoint does not play animations, and Excel displays saved formula values without recalculating formulas or running macros. Additional image and media support depends on the available readers and codecs. See [formats and capabilities](winixpreview/docs/formats.md) and the [Winix Preview guide](winixpreview/README.md).

### File details and checksums

Switch between Quick Preview and the Details pane while keeping the selected file. Inspect its metadata and use the checksum tools from the same workspace.

![Winix Explorer Details pane showing document metadata and checksum tools](docs/images/screenshots/winix-explorer-details-pane.jpg)

## This PC

**Your folders, drives and network locations in one dashboard.** This PC brings personal folders and connected storage together, with capacity, free-space and connection information where available.

![Winix Explorer This PC dashboard with personal folders, drives, free-space indicators and a network location](docs/images/screenshots/winix-explorer-this-pc.jpg)

- **Folders that suit your workflow:** add or edit folder entries, choose the dashboard layout and zoom, and customize the page's name and icon.
- **Drives at a glance:** browse internal, removable and supported encrypted volumes, with their available storage and connection state.
- **Virtual drive letters:** assign **C: through Z:** to eligible volumes and change or swap supported assignments. Letters are display preferences; Linux paths and mount points stay unchanged.
- **Storage actions in context:** open, mount, unmount, eject or safely remove supported devices, inspect Properties or open disk-management tools.
- **Network locations:** organize supported SMB/SFTP locations and mounted shares, manage saved connections and copy password-free addresses.
- **Encrypted volumes:** register existing VeraCrypt or TrueCrypt containers and drives, unlock them into a tab or window and lock them again.

Pin frequently used locations to the sidebar or Start favorites for quicker access. Storage operations use the system's normal services and authorization. Read the [This PC guide](this-pc/README.md) for the available actions and requirements.

## Use Winix from other applications

**Make Winix Explorer your default file manager and use its interface to choose files in other applications.**

Default folder handling lets compatible applications open folders in Winix, including the familiar “open containing folder” workflow used by messaging applications and web browsers. File-dialog integration also brings Winix's navigation, search, Ribbon and Preview pane into compatible Open/Save and attachment dialogs.

This supports everyday workflows such as choosing an attachment in a messaging app like **Telegram**, uploading a file through a browser or selecting where to save a download, when the application uses the supported desktop integration. Choose local or mounted files, multiple files, folders and file-type filters through the same Explorer interface.

Configure → Winix → General provides separate controls for default folder handling, **Meta+E**, portal file dialogs and additional GTK/Qt dialog routing. The choices are opt-in and reversible. The installed package and public launch command are **`winix-explorer`**; stock Dolphin can remain installed.

Browsers need their “ask where to save” preference to show a download-location prompt. Applications with custom internal pickers may retain those pickers. See [desktop integration](docs/desktop-integration.md) and [file-dialog coverage](docs/file-dialogs.md) for setup and supported routing.

## Download and install

**[Download 0.1.0 Beta](https://github.com/Winix-Project/winix-explorer/releases/tag/v0.1.0-beta)** · [Browse all releases](https://github.com/Winix-Project/winix-explorer/releases)

Choose the package for your distribution below. The same files are listed under **Assets** on the release page.

| Distribution | Package | Architecture |
| --- | --- | --- |
| Debian 13 and Ubuntu 25.04 or newer | [**DEB**](https://github.com/Winix-Project/winix-explorer/releases/download/v0.1.0-beta/winix-explorer_0.1.0.beta_amd64.deb) | amd64 |
| Fedora 41 or newer | [**RPM**](https://github.com/Winix-Project/winix-explorer/releases/download/v0.1.0-beta/winix-explorer-0.1.0-0.1.beta.x86_64.rpm) | x86_64 |
| Arch Linux | **Support planned for a later release** | — |

The complete packages include Winix Preview and the Explorer components. Winix Copy and Winix Desktop remain separate optional projects.

Read the [Debian/Ubuntu installation guide](docs/packaging.md) or the [Fedora installation guide](docs/fedora-packaging.md) for installation, dependencies and tested distribution versions.

### Debian and Ubuntu — DEB

These terminal commands require `curl` and save the installer in your current directory. APT resolves the package's system dependencies.

```sh
curl -fLO https://github.com/Winix-Project/winix-explorer/releases/download/v0.1.0-beta/winix-explorer_0.1.0.beta_amd64.deb
sudo apt install ./winix-explorer_0.1.0.beta_amd64.deb
```

### Fedora — RPM

Download the RPM and install it with DNF so its system dependencies are resolved:

```sh
curl -fLO https://github.com/Winix-Project/winix-explorer/releases/download/v0.1.0-beta/winix-explorer-0.1.0-0.1.beta.x86_64.rpm
sudo dnf install ./winix-explorer-0.1.0-0.1.beta.x86_64.rpm
```

If you downloaded through your browser, open a terminal in the folder containing the package and run the matching install command above.

### Start Winix Explorer

Open **Winix Explorer** from your applications menu, or run the installed application:

```sh
/usr/bin/winix-explorer
```

To use it as your default file manager or in supported Open/Save dialogs, follow [Use Winix from other applications](#use-winix-from-other-applications).

## Build from source

The reference build environment is **Debian 13, Qt 6.8 and KDE Frameworks 6**. From the repository root:

```sh
sudo sh tools/install-build-deps.sh
python3 -B tools/reconstruct-host.py --download
python3 -B tools/bootstrap-rust.py
export PATH="$PWD/work/toolchains/rust/bin:$PATH"
python3 -B tools/build.py --components all --jobs 4
```

The dependency installer changes system packages. Reconstruction verifies pinned Debian inputs; the Rust bootstrap installs its pinned toolchain beneath `work/`. Initial dependency and backend downloads need network access. Component builds stage files locally.

Launch the built application:

```sh
WINIXEXPLORER_EXECUTABLE="$PWD/work/build-host/bin/winix-explorer" ./run-winixexplorer.sh
```

The development launcher registers a desktop entry and uses a separate preferences profile. Its default executable selection can prefer an existing user-local installation, so keep the explicit override when testing this build. See [building](docs/building.md), [source reconstruction](docs/reassemble.md) and [runtime identity](docs/identity.md).

For a complete Debian package build and its maintained validation workflow:

```sh
python3 -B tools/release.py --plan
python3 -B tools/release.py --jobs 3
```

This workflow needs the [documented prerequisites and desktop session](docs/release-workflow.md). Fedora has a separate [native build and validation process](docs/fedora-packaging.md). Build success alone is insufficient to approve a release.

## Contribute and report problems

```sh
python3 -B tools/check-public-source.py
python3 -B -m unittest discover -s tests -v
```

Use the [test guide](docs/testing.md) for component and runtime checks. Contributions should preserve upstream notices and include reproducible verification. See [CONTRIBUTING](CONTRIBUTING.md), [security reporting](SECURITY.md) and the [changelog](CHANGELOG.md). Share synthetic examples and redacted logs.

The [repository content policy](docs/repository-content.md) explains what belongs in Git, what stays local and what is distributed separately with release packages. Build trees, workstation logs, profiles, credentials and unreviewed captures stay out of the public source.

## Credits and license

**Founder and developer: JokanderX · Contact: [abrt2551@gmail.com](mailto:abrt2551@gmail.com)**

**License: GPL-3.0-or-later.** Winix Explorer is based on KDE Dolphin 25.04.3 with Debian 13 maintenance patches. It is an independent project; KDE Dolphin and other upstream authors retain their attribution. Component and asset licenses remain documented in the [license map](docs/licensing.md), [LICENSE](LICENSE) and accompanying notices.

[Winix Project](https://github.com/Winix-Project) · [Project decisions](docs/project-decisions.md) · [Development log](docs/development-log.md)
