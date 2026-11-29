# Changelog

## 0.1.0 Beta — 2026-11-29

First public Beta, dated 2026-11-28 in canonical AppStream metadata. The [final package validation](docs/release-validation-20261128.md) records accepted DEB/RPM hashes and completed local release checks. Release: [v0.1.0-beta](https://github.com/Winix-Project/winix-explorer/releases/tag/v0.1.0-beta). Earlier development artifacts retain their original versions, dates and hashes.

- Linux file management built on KDE Dolphin 25.04.3, with an Explorer-inspired interface, independent settings and retained upstream credits.
- Configurable Ribbon, classic context menus, This PC, appearance preferences, Details/Details Tree, Tiles and Content views, checksums and integrated Winix Preview.
- Optional default file manager, Meta+E and compatible Open/Save dialogs using Explorer's shared window, Ribbon, search and side panes. All desktop integration options start disabled and support reversal.
- New profiles disable selection checkboxes and Information Panel hover updates, restore the previous session and remember each folder's view style.
- Coordinated Navigation sections, Search Ribbon filters, exclusive Preview/Details panes, Recycle Bin naming under C/POSIX locales and selectable, theme-aware Markdown previews. Unfinished contextual Ribbon tabs remain deferred.
- Public Qt startup APIs and position-independent executables avoid the former exact Qt private ABI requirement. Disabled drag-hover activation remains disabled on newer Qt.
- One DEB intended for Debian 13 / Ubuntu 25.04 onward and one RPM built on Fedora 41 for the tested Fedora range. Preview uses private, pinned FFmpeg 7.1.5 decode libraries with matching source and notices; Bubblewrap 0.13.1 is packaged privately. Qt, KDE, glibc, drivers and system services remain distribution-managed.
- Package installation uses PackageKit's system D-Bus interface, avoiding its changing Qt wrapper ABI while retaining native authorization.
- Source reconstruction, package tooling, contribution/security guidance, publication checks and Debian CI preparation accompany the code. The repository excludes local development evidence and generated packages.

See the [test guide](docs/testing.md), and the [Debian/Ubuntu](docs/packaging.md) and [Fedora](docs/fedora-packaging.md) package guides. The current receipt belongs to the exact named Beta installers; altered binaries require their own validation.
