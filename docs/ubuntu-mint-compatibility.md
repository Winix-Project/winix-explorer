# Ubuntu Linux Mint and Zorin OS compatibility evidence

**Current status:** 0.1.0 Beta / experimental is in preparation. The corrected
single DEB described first passed bounded checks on Ubuntu 25.04, 25.10, 26.04
and 26.10. Later sections retain earlier package failures and superseded solver
results; those failures do not describe the corrected candidate. No new Beta
artifact inherits those results automatically. Mint and Zorin remain unverified.

## Corrected single DEB candidate, 2026-11-26

The modern-Ubuntu fix builds one amd64 DEB from the Debian 13 baseline.
It removes the two confirmed changing-SONAME requirements and declares the
previously missing `qt6-wayland` shell integration package:

- Five FFmpeg 7.1.5 decode libraries live in a private Preview directory.
  Only the worker and those libraries search it. Qt multimedia and other
  applications retain the distribution's FFmpeg. Full corresponding library
  source and LGPL notices are supplied in the same DEB. Winix owns updates
  to this private copy; see [packaging](packaging.md).
- Repository and local-file installation call the actual PackageKit 1.x D-Bus
  service. Qt wrapper ABI 1/2 is no longer an application dependency. Trusted
  repository flags and system polkit authorization are preserved.
- Qt 6.10 changed negative timer intervals into 1 ms. Folder drag-hover
  activation now stores its disabled delay separately and stops pending timers,
  preserving the disabled setting across Qt versions. The focused regression
  runs against both the baseline Qt and modern Ubuntu Qt.

The approved 2026-11-25 release is unchanged. This is a separately identified
candidate, not a newly certified official desktop release. Exact artifact
identity and observed coverage are recorded in the
[validation report](validation/2026-11-26-ubuntu-deb-compatibility-fix.json).
The target is Ubuntu 25.04 onward and Debian 13 on amd64. No distribution-name
or exact Qt-version pin is added, and untested future systems are not guaranteed.

Initial retries are retained in the local QA directory. The missing-sandbox
fixture now copies its core dependency along with the deliberately relocated
inspector, so its assertion reaches the sandbox failure. GUI automation uses
an X11 window manager and both activates and focuses the target window; initial
GUI attempts did not reliably activate/focus the target. The final confirmed
rename route initially used the Ribbon button. The F2 follow-up identified the
actual input error: xdotool 3.20160805.1 injects Alt+F2 with newer XKB data.
The same DEB now passes F2 rename, copy, cut/move and permanent delete on both
26.04 and 26.10 using xdotool 4.20260303.1, without diagnostic injection or an
application rebuild. The [upstream function-key fix](https://github.com/jordansissel/xdotool/releases/tag/v4.20251130.1)
corresponds to the captured AltModifier/NoModifier events. The maintained
[GUI check](../tools/check-gui-file-operations.py) rejects the old tool before
launching the application; its [pinned QA tool recipe](../tools/qa-xdotool.json)
records the source, revision and build target. Installed smoke checks use a
private D-Bus configuration, preventing unrelated portal activation/FUSE mounts
inside their temporary profiles. These corrections do not weaken the production
sandbox. Native Qt/GTK chooser tests use the installed provider and integration
helper; test executables and fixture clients are separate QA material.

Recorded: 2026-11-25 16:42, Africa/Tunis (24-hour time).
Updated: 2026-11-25 16:54, Africa/Tunis (24-hour time), to add Zorin OS.

Historical status (2026-11-25): deferred at the user's request. The Debian 13 amd64 package failed
dependency resolution in Ubuntu, Linux Mint and Zorin OS. Supporting these systems
needs separate compatibility work and validation. These failures do not establish
that porting to those systems is impossible.


## Historical first DEB verification on 2026-11-26 — superseded candidate

The exact then-current Debian 13 archive `winix-explorer_0.1.0_amd64.deb`, SHA-256
`bf3a52d3ba674b60369c4198e1825596ab1e54a88afd32ea66faad4d80942213`, is tested without
repacking or rebuilding. This supersedes the old archive's Qt-private-ABI and
7.1.5-floor observations below for the current artifact, while retaining the
historical failure transcription.

| Ubuntu target | Signed repository resolution | Observed runtime coverage |
| --- | --- | --- |
| 25.04 | Pass | Fresh VM installation; 21 installed ELF dependencies and five addons; 40 Preview tests without skips; native KWin/Wayland startup. Initial GUI copy/rename pass; the focus-related move-driver failure is not rerun after the founder redirects work to newer targets. |
| 25.10 | Pass | Same DEB installs; 21 ELF files and all five addons; GUI copy/rename/move/delete; 40 Preview tests without skips; native KWin/Wayland startup; independent worker restrictions; reinstall/remove/purge and preservation checks. |
| 26.04 | Blocked | No desktop/runtime claim: six required packages are unavailable. |
| 26.10 | Blocked | No desktop/runtime claim: the same six required packages are unavailable. |

The unavailable requirements are `libavcodec61`, `libavformat61`, `libavutil59`,
`libswscale8`, `libswresample5`, and **`libpackagekitqt6-1`**. The newer targets
provide the FFmpeg 8 ABI family and `libpackagekitqt6-2`. The worker directly
imports the old FFmpeg SONAMEs. The main executable, chooser and service-menu
installer directly import `libpackagekitqt6.so.1`; this is a real ELF requirement,
not merely an unnecessarily strict package-version comparison. The current
archive has no direct Qt-private-ABI pin. GNOME versus KDE does not supply these
missing library ABI packages.

APT uses independent empty package states and freshly downloaded, signature-checked
release, updates and security indexes for each suite, with all four archive
components enabled. These are dependency-resolution experiments, not executions
inside Ubuntu 26 desktops. Actual 25.04/25.10 checks use separate ordinary-user
KVM guests with checksum-verified Canonical cloud images and native distribution
packages. No source/build objects are substituted into the application payload.

The 25.10 installed checker initially failed cleaning a temporary document-portal
FUSE mount after runtime assertions passed. Its rerun uses the existing restricted
D-Bus fixture. The first GUI driver's post-rename focus issue is corrected by
leaving the editor and checking the actual cut URI/MIME data. Original failures
are retained. A privileged observer verifies the non-dumpable Preview worker
running as UID 1000, after its seccomp filter is installed: seccomp mode 2,
NoNewPrivs, zero effective capabilities, separate network namespace, 512 MiB
memory, no swap, 32 tasks and one CPU quota. The production sandbox source matches
the frozen package inputs; no sandbox restriction is relaxed.

The 25.10 lifecycle checks preserve three configuration fixtures and all 149
stock `dolphin-data` regular files. Ordinary removal leaves only the managed
AppArmor conffile among the 512 application regular files; purge removes it too.
Both task-owned guests are shut down, while their caches/images remain available.
The temporary Brave Codex profile is deleted at the user's request; no DistroSea
runtime installation is counted.

The [validation index](validation/2026-11-26-ubuntu-deb-matrix.json) records exact
checks and fixture corrections. Private raw evidence is under
`work/qa-ubuntu-matrix-20261126/`. Full interactive GNOME/Plasma behavior, every
GUI action, browser/VM chooser clients, live SMB/SFTP and physical storage remain
unverified. This is bounded compatibility evidence, not a new release or a claim
that every function works on every distribution. Mint/Zorin work remains deferred.

## Package involved

The Ubuntu solver identified the attempted package as
`winixexplorer:amd64=0.1.0`, the earlier package name. The current public package
name is `winix-explorer`. When resuming, record the actual archive's Package,
Version, SHA-256 and Depends fields; a package-name change alone does not resolve
library compatibility. The maintained binary package currently targets Debian 13;
see [the package guide](packaging.md).

## Ubuntu failure and corrected system version

The guest's `/etc/os-release` confirmed **Ubuntu 26.04.1 LTS**, version ID
`26.04`, codename `resolute`. The initial identification as Ubuntu 25.10 came
from a stale VM name and was incorrect. Do not reuse the earlier comparison
against Ubuntu 25.10 packages.

The terminal reported:

```text
Error: Unable to satisfy dependencies. Reached two conflicting assignments:
1. winixexplorer:amd64=0.1.0 is selected for install
2. winixexplorer:amd64 Depends libavcodec61 (>= 7:7.1.5)
   but none of the choices are installable:
   [no choices]
```

Other displayed dependencies included `libswresample5 (>= 7:7.1.5)`,
`libswscale8 (>= 7:7.1.5)` and `qt6-base-private-abi (= 6.8.2)`.
Ubuntu 26.04's official package listings use Qt 6.10.2 and the FFmpeg library
family containing `libavcodec62`. This repository comparison was not an
`apt-cache policy` query inside the guest.

Internet access was subsequently verified inside the guest: two successful
replies from `1.1.1.1` with 0% packet loss, and successful IPv4 name resolution
for `archive.ubuntu.com`. No successful package installation was verified.

## Linux Mint failure

The error was read directly from the Mint desktop terminal. The attached ISO
was named `linuxmint-22.3-cinnamon-64bit.iso`; the running Mint version still
needs confirmation from `/etc/os-release` before using it as a build target.

The clearest version mismatch was:

```text
Depends: libqt6core6t64 (>= 6.8.2) but 6.4.2+dfsg-21.1build5 is to be installed
```

Many KDE Frameworks 6 packages were reported as `not installable`, including
`libkf6kiocore6 (>= 6.8.0)` and `libkf6kiofilewidgets6 (>= 6.11.0)`.
The output also listed the unmet Qt private ABI, FFmpeg libraries,
`bubblewrap (>= 0.12.0)` and `systemd (>= 257)` requirements, and ended with:

```text
E: Unable to correct problems, you have held broken packages.
```

That final generic message does not by itself prove that packages were manually
held. Package availability needs checking against the enabled repositories and
their current indexes. Unlike Ubuntu 26.04's newer library family, the Qt version
shown on Mint is below the package's ordinary minimum requirement as well.

## Zorin OS failure

Recorded from the Zorin desktop terminal on 2026-11-25 at 16:54, Africa/Tunis.
The attached ISO was named `Zorin-OS-18.1-Core-64-bit.iso`; confirm the running
release from `/etc/os-release` before selecting a compatibility build target.

The terminal displayed the same ordinary Qt minimum-version mismatch seen on
Mint:

```text
Depends: libqt6core6t64 (>= 6.8.2) but 6.4.2+dfsg-21.1build5 is to be installed
```

Examples of additional displayed failures were:

```text
Depends: libkf6kiocore6 (>= 6.8.0) but it is not installable
Depends: libkf6kiofilewidgets6 (>= 6.11.0) but it is not installable
Depends: libswresample5 (>= 7:7.1.5) but it is not installable
Depends: libswscale8 (>= 7:7.1.5) but it is not installable
Depends: qt6-base-private-abi (= 6.8.2) but it is not installable
```

The output also listed unavailable KDE Frameworks 6 packages,
`libmagickwand-7.q16-10`, `libpackagekitqt6-1`, `dolphin-data` and `baloo6`,
alongside the `bubblewrap (>= 0.12.0)` and `systemd (>= 257)` requirements.
The final error was:

```text
E: Unable to correct problems, you have held broken packages.
```

This closely matches the Mint failure: the Qt candidate is too old even for the
ordinary Qt dependency, and other required library families are unavailable to
the current resolver. The final message alone does not establish manually held
packages. Confirm repositories and candidate versions before deciding the exact
porting requirements. No successful installation or runtime compatibility was
verified on Zorin OS.

## Why dependency edits alone are insufficient

- Ordinary Qt dependencies already allow newer versions, for example
  `libqt6core6t64 (>= 6.8.2)`. The exact equality applies to the private ABI.
  The archived host uses `QX11Info::nextStartupId()`; the inspected development executable
  imports that symbol under `Qt_6_PRIVATE_API`. The builder reads the private ABI
  provided by its build system's Qt and adds it explicitly. The subsequent
  public-Qt-API source fix captures the X11 startup ID before QApplication
  consumes it and removes that explicit pin from future builds. The archived
  official package and the installation failures recorded here are unchanged.
- The inspected Preview worker requires `libavcodec.so.61` by its ELF dependency
  name. `libavcodec.so.62` does not automatically satisfy that requirement.
  The existing package already allows newer package versions within
  `libavcodec61`. The subsequent [isolated FFmpeg experiment](ffmpeg-7.1.1-compatibility-review.md)
  found functional compatibility with the tested Ubuntu `7:7.1.1-1ubuntu1.3`
  libraries and no new observed failures relative to 7.1.5. The user subsequently
  approved 7.1.1 as the functional minimum and assigned system-library security
  updates to the distribution/user. The maintained builder now generates
  `>= 7:7.1.1` for these five tested library packages; the existing official
  archive is unchanged. This does not supply the different ABI family required
  by Ubuntu 26.04 or establish full Ubuntu installation compatibility.
- `sudo apt update` refreshes repository indexes. It does not rebuild the
  application for a different library ABI or supply every missing library family.

The owning dependency generator is `binary_dependencies()` in
[the Debian builder](../tools/build-debian-package.py). Preview's current library
lookup and linkage are in [its CMake configuration](../winixpreview/CMakeLists.txt).

## Work to resume

1. Confirm each running distribution and release from `/etc/os-release`, inspect
   the exact attempted archive, and query installed/candidate versions and enabled
   repositories. Refresh indexes if needed before drawing availability conclusions.
2. Adapt the build and any affected source to the target's Qt, KDE and FFmpeg
   interfaces. Consider replacing avoidable Qt private API usage. Audit generated
   minimum versions rather than weakening dependency metadata without evidence.
3. Check Mint's and Zorin OS's older library environments and the Preview
   requirements for Bubblewrap, systemd and resource delegation. Preserve the
   sandbox guarantees while determining which targets can be supported.
4. Build and validate packages for the chosen targets, including Explorer startup,
   addons, Preview and its sandbox, desktop integration, and package lifecycle.
   Use the maintained [release workflow](releasing.md) if producing an official
   release; extend its target support rather than treating a development build
   as an approved release.

## Reference material

- [Ubuntu 26.04 Qt Multimedia dependencies](https://packages.ubuntu.com/resolute/amd64/libqt6multimedia6)
- [FFmpeg library versioning and compatibility](https://ffmpeg.org/doxygen/trunk/index.html)
- [Debian shared library dependency generation](https://manpages.debian.org/trixie/dpkg-dev/dpkg-shlibdeps.1.en.html)


## Subsequent private sandbox source update

The source now builds a private Bubblewrap 0.13.1 helper and removes its external
Bubblewrap runtime dependency; see [the dependency guide](bundled-bubblewrap.md).
The standalone helper and the packaged AppArmor policy lifecycle are verified in
a disposable Ubuntu 25.04 VM. This does not replace the archived package or
resolve the other distribution dependencies recorded above, and is not a full
Ubuntu, Mint, Zorin or Fedora application compatibility certificate.
