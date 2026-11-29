# Debian and Ubuntu amd64 package

The complete package contains the Explorer host, This PC, Ribbon, Explorer Experience, Context Menu and Winix Preview, including its Office backends. The reference build environment is **Debian 13 amd64**. The intended distribution model is one DEB for Debian 13 and Ubuntu 25.04 onward, with each claimed target verified using the exact same file.

**Current version: 0.1.0 Beta.** The first AppStream entry owns product version, development channel and date. The [current final validation](release-validation-20261128.md) records the exact accepted DEB on Debian 13 and Ubuntu 25.04/25.10/26.04/26.10. Download the [public Beta](https://github.com/Winix-Project/winix-explorer/releases/tag/v0.1.0-beta); prior package receipts remain historical.

The [2026-11-26 Ubuntu-compatible candidate](validation/2026-11-26-ubuntu-deb-compatibility-fix.json) remains historical. Its Debian coverage gap does not describe the final Beta: the new exact installer has completed its separate Debian/Ubuntu matrix above. Hardware, live shares and client-specific integration retain the current receipt's limits. See [Fedora packaging](fedora-packaging.md) for the shared RPM.

## Package and launch commands

The package and public launch command are **`winix-explorer`**, alongside the suite's `winix-copy` and `winix-desktop` names. The retained internal executable is `winixexplorer`; private library, plugin, configuration, desktop and D-Bus identities preserve existing integrations and profiles.

APT relationships replace an old `winixexplorer` package without force-overwriting files or deleting user settings. The required isolated transition test checks payload hashes, the public command, preserved settings and stock Dolphin files. Installing a new archive with the same Debian version may require an explicit reinstall; an older locally versioned package can also sort above a Beta version. Inspect the exact installed and candidate versions before any transition.

The human-facing product version is 0.1.0 Beta. The current builder encodes the development channel as `0.1.0~beta` in the Debian package version; use the filename actually produced by the build. Do not relabel an old `0.1.0` archive as the new Beta.

## Build

Use the [unified release workflow](release-workflow.md) for a complete isolated build and validation run:

```sh
python3 -B tools/release.py --plan
python3 -B tools/release.py --jobs 3
```

It prepares separate build/runtime filesystems, runs required checks and saves an approved bundle only after its gates pass. The CI profile omits real desktop checks and remains a candidate. Fedora uses its separate native workflow.

For development packaging after installing the [build dependencies](building.md):

```sh
python3 -B tools/reconstruct-host.py --download
python3 -B tools/bootstrap-rust.py
export PATH="$PWD/work/toolchains/rust/bin:$PATH"
python3 -B tools/build-debian-package.py --testing --jobs 4
```

The default output directory is `work/packages/debian13-amd64/`, with the DEB, `SHA256SUMS` and a JSON build receipt. Existing artifacts are refused. `--output-dir`, `--source-dir` and `--work-dir` select separate development paths. `--version` asserts the canonical product identity; it does not invent another release.

The default maintainer is **JokanderX <abrt2551@gmail.com>**. `DEBFULLNAME` and `DEBEMAIL` may identify a distinct package maintainer. The builder uses the canonical AppStream description and project URLs.

All CMake installations use private `DESTDIR` staging. Building does not install the package on the workstation or change desktop defaults.

## Runtime contents and dependencies

Libraries and plugins live below `/usr/lib/winixexplorer`; system helpers use `/usr/libexec`, and Preview uses `/usr/libexec/winixpreview`. Development SDK files and static archives are omitted from the runtime payload. The builder checks ELF architecture, permissions, symlinks, installed search paths and required addons.

The host uses public Qt startup APIs and position-independent executables. Package checks reject direct private Qt imports, Qt copy relocations and unexpected Qt private ABI dependencies. Ordinary system-library minimum versions still apply.

The combined DEB builds a private **FFmpeg 7.1.5** decode runtime using the [pinned recipe](../tools/bundled-ffmpeg.json). Only Preview's worker searches `/usr/lib/winixexplorer/compat/ffmpeg`. System Qt multimedia and other applications keep their own libraries. There is no global library-path override or `ldconfig` registration.

The private build omits network protocols, capture devices, encoders and muxers. Local-file demuxing and decoding remain enabled, including software AV1 through the system dav1d library. Formats requiring omitted external codec libraries are outside the claimed coverage. The complete corresponding FFmpeg source, LGPL notices and configure recipe ship under `/usr/share/doc/winix-explorer/bundled-ffmpeg`. **Winix is responsible for rebuilding this private copy for security updates.** The [system FFmpeg 7.1.1 experiment](ffmpeg-7.1.1-compatibility-review.md) is historical evidence for system-library builds.

PackageKit operations use its system D-Bus service and normal polkit authorization. The package does not depend on a particular PackageKit Qt wrapper SONAME. Qt, KDE, glibc, graphics drivers and system services remain system-managed.

Explicit dependencies include `qt6-svg-plugins` for icon rendering, `kio-extras` for filename search, `qt6-wayland` for Wayland shell integration, and `xdg-desktop-portal` / `qt6-xdgdesktopportal-platformtheme` for chooser routing.

Preview includes a private Bubblewrap 0.13.1 helper and manages only its own AppArmor policy. Sandboxed previews require a working systemd user manager and delegated resource controllers. See [sandbox packaging](bundled-bubblewrap.md).

## Defaults and desktop integration

New profiles disable item checkboxes and Information Panel hover updates, restore the previous session and remember each folder's view style. Explicit existing preferences remain in effect.

Default folder handling, Meta+E, portal file dialogs and additional GTK/Qt routing all start disabled. Configure → Winix → General provides independent controls; disabling restores owned settings while preserving later external choices. The chooser reuses Explorer's main window and installed components. See [desktop integration](desktop-integration.md) and [file dialogs](file-dialogs.md) for session refresh, supported clients and limits.

## Inspect, install and remove

After choosing a reviewed archive, verify its matching manifest in an isolated target system. The glob below assumes exactly one DEB in the directory:

```sh
sha256sum -c SHA256SUMS
dpkg-deb --info ./winix-explorer_*.deb
sudo apt install ./winix-explorer_*.deb
```

APT resolves dependencies from the target's configured repositories. Run the installed checker as an ordinary user:

```sh
python3 -B tools/check-debian-install.py --output work/qa-installed/results.json
```

It checks library resolution, executable startup and five addon mappings in a disposable offscreen profile. Separate native display, Preview sandbox, integration, storage and lifecycle checks remain required. Remove with `sudo apt remove winix-explorer`; purge package-managed configuration with `sudo apt purge winix-explorer`. Package removal preserves personal application settings.

Distribute the corresponding checked source, pinned inputs, notices, checksums and validation with the binary. Generated packages stay out of the source repository; see [repository contents](repository-content.md).

## Product metadata and local installers

The [canonical AppStream metadata](../changes/additions/packaging/debian/org.winix.Explorer.metainfo.xml) supplies JokanderX, GPL-3.0-or-later, package mapping, contact, project URLs and the English product description. The builder uses those paragraphs for Debian control metadata. Archive checks compare them, and the installed checker verifies the application's author and license while retaining upstream credits.

**Discover 6.3.6's local DEB view has a separate limitation.** Its [generic PackageKit resource](https://github.com/KDE/discover/blob/v6.3.6/libdiscover/backends/PackageKitBackend/PackageKitResource.h#L44-L47) returns an empty author, and [PackageKit 1.3.1's APT handler](https://github.com/PackageKit/PackageKit/blob/v1.3.1/backends/apt/apt-job.cpp#L803-L827) supplies `unknown` for the license. The [local-file resource](https://github.com/KDE/discover/blob/v6.3.6/libdiscover/backends/PackageKitBackend/LocalFilePKResource.cpp) does not extract the embedded AppStream developer, license or icon. Its header may therefore show Unknown author/Unknown license despite correct package/application metadata. A rebuild is not claimed to fix those fields.

The homepage is the Winix organization; source and issue URLs identify the planned `Winix-Project/winix-explorer` repository. Those metadata values do not establish that publication has occurred.
