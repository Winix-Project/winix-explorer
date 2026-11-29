# Fedora development package

**Current version: 0.1.0 Beta.** The recipe encodes that channel as RPM
Version `0.1.0`, Release `0.1.beta`. The [final Beta receipt](release-validation-20261128.md)
records the same accepted RPM on Fedora 41/42/43/44/45. Download the [public Beta](https://github.com/Winix-Project/winix-explorer/releases/tag/v0.1.0-beta). Historical `0.1.0-3` filenames/checksums below retain their original
candidate identity; they do not stand in for the new Beta results.

This work targets **Fedora 41 x86_64 as the minimum target**, with compatible Fedora updates. It builds the full Winix Explorer runtime,
including its five addons and the Office-capable Preview worker. The application
version and product identity come from the same canonical AppStream metadata as
the Debian package. Current acceptance belongs to the exact installer hashes and recorded
checks in the Beta receipt; a newly changed Fedora candidate requires its own
validation and does not replace an immutable accepted bundle.

## Build inputs and isolation

Use a disposable Fedora 41 build environment for the baseline package. The package recipe is generated
from [the spec template](../packaging/fedora/winix-explorer.spec.in) and the shared
[Fedora build dependency list](../tools/fedora-build-dependencies.txt). It uses
Fedora's native Qt, KDE Frameworks, ImageMagick and Rust packages. Preview's
five FFmpeg libraries are built from the pinned 7.1.5 source and installed under
`/usr/lib/winixexplorer/compat/ffmpeg`; their source and notices accompany the RPM. The
existing pinned CMake downloads and Cargo lockfiles still apply; the initial
build needs network access to fetch those sources.

On the source preparation machine, reconstruct the checksum-pinned host:

```sh
python3 -B tools/reconstruct-host.py --download
```

This source preparation command uses `dpkg-source`. It may run on Debian before
copying the repository's checked public source and reconstructed `work/source`
to the Fedora build environment. The resulting source archive and source RPM
include the reconstructed host, so rebuilding the source RPM on Fedora does not
need Debian tools. Exclude workstation profiles, credentials and other `work/`
contents when transferring source.

Minimal Fedora OCI images restrict RPM installation to `en_US`. In a disposable
container, enable all installation languages before installing dependencies
(`%_install_langs all` in its RPM macro configuration). An already provisioned
container also needs `kf6-kio-doc` reinstalled with that setting and documentation
enabled. The required Arabic regression uses its real `kio6.mo` catalog; the
staging tool checks for it before compilation. `kio-extras` supplies the thumbnail
providers exercised by the component tests. KIO File Widgets embeds the default
new-file templates; Explorer recognizes the folder template by its desktop-file
identity and retains the older resource-path fallback.

Install the build requirements inside Fedora, then run:

```sh
python3 -B - <<'PY'
from pathlib import Path
import subprocess
requirements = [line.strip() for line in Path('tools/fedora-build-dependencies.txt').read_text().splitlines()
                if line.strip() and not line.lstrip().startswith('#')]
subprocess.run(['sudo', 'dnf', 'install', '-y', *requirements], check=True)
PY
python3 -B tools/build-fedora-package.py --jobs 3
```

The builder defaults to Fedora 41 and refuses a different native environment.
It produces one binary intended for Fedora 41, 42, 43, 44 and 45. Newer native
build targets are refused: retaining the oldest supported compiler and library
baseline is part of this packaging policy. Validate the exact same RPM on every
claimed target; intended versions are not test results. `--spec-only PATH` renders the recipe
on any host.

Keep compilation caches. After a failed/interrupted build, use `--resume` with
the same work directory and native compiler/runtime environment. After reviewing
source changes, use `--resume --refresh-source`. The builder verifies the cached
source manifest, archives prior inputs/runtime/test evidence, updates only changed
source files, and uses RPM's `--noprep` to rerun the full build/install/check/package stages. CMake
retains native object files and rebuilds affected targets. Existing output bundles
are refused: select a fresh output path for a later candidate. The builder passes
`--noclean` to retain compilation material after success. Run only one builder
against a work directory at a time. Do not reuse native
objects across Fedora versions or compiler/Qt/Rust environments.

The native `rpmbuild -ba` invocation builds all components into private staging
directories, retains notices for the host/addons/assets/Rust crates and runs the
existing required component matrix in `%check`. It packages runtime material
only. The existing legacy `WINIXEXPLORER_DEBIAN_PACKAGE` CMake switch selects
redistributable icons and the private installation layout; it does not invoke
Debian package tools during the Fedora compilation.

Outputs under `work/packages/fedora-compatible-x86_64/` include:

- `winix-explorer-VERSION-RELEASE.x86_64.rpm` and its source RPM;
- the matching checked source archive and generated spec;
- the source-file manifest, installed build package versions and checksums.

The source RPM can subsequently be submitted to a clean Fedora Mock build with
`mock --enable-network -r fedora-41-x86_64 --rebuild SOURCE.src.rpm`. This is a local development
recipe with pinned network fetches, not a claim of acceptance into Fedora's
official repositories or suitability for an offline Fedora build service.
For a direct native source-RPM rebuild with retained build material, use
`rpmbuild --rebuild --noclean SOURCE.src.rpm`.

## Runtime and verification

Private libraries and plugins retain the existing `/usr/lib/winixexplorer`
layout; helpers live under `/usr/libexec`. The public command remains
`winix-explorer`, with the retained `winixexplorer` compatibility executable.
RPM generates the system ELF requirements; explicit dependencies supply KDE
workers, image plugins, portal support and other runtime commands/data. Fedora's
FFmpeg SONAME family is private to Preview; the system Qt multimedia backend
continues to use Fedora's native multimedia libraries. PackageKit is accessed
through its system D-Bus API rather than an ABI-sensitive Qt wrapper.

Fedora uses SELinux. The package retains Preview's private Bubblewrap 0.13.1
helper and the existing sandbox restrictions. It ships the AppArmor template
as data without installing Debian lifecycle hooks or changing host SELinux
policy. Container compilation/offscreen startup do not certify a real SELinux
desktop or Preview's delegated systemd resource limits.

Install and inspect the exact candidate inside a disposable Fedora test system:

```sh
sha256sum -c SHA256SUMS
sudo dnf --setopt=localpkg_gpgcheck=False install ./winix-explorer-*.x86_64.rpm
rpm -V winix-explorer
python3 -B tools/check-fedora-install.py --output work/fedora-installed/results.json
sudo dnf remove winix-explorer
```

Use a directory containing exactly one binary RPM for that command. Run the installed application checker as an ordinary user. It checks all ELF
dependencies, the public launcher, metadata, private sandbox version and loading
of all five addons in a disposable offscreen profile. Separate real-session
Preview, native display and lifecycle checks must record their exact coverage.
Installation leaves folder associations, Meta+E and chooser routing opt-in.

This local development RPM is unsigned. The command above disables signature
checking for the supplied local file only; Fedora repository package signatures
remain checked. Verify the matching SHA-256 manifest before installing it.

## Historical shared RPM: completed Fedora 41–45 verification

The same **winix-explorer-0.1.0-3.x86_64.rpm**, SHA-256 `09134e4808809119b396c35d4908115a7538b624781e1ce6802a473b685841c3`, passes the recorded checks on Fedora **41, 42, 43, 44 and 45 x86_64**. See the [complete validation receipt](validation/2026-11-26-fedora-unified-rpm.json). The local bundle is `work/packages/fedora-compatible-x86_64/`; it includes source, the source RPM, environment, requirements, checksums and validation.

Each target passes native dependency resolution, verification of 26 installed ELF files and all five addons, X11 copy/F2 rename/cut/move/permanent-delete operations, native Wayland startup under isolated Weston/Pixman, all 40 Preview integration cases without skips, H.264/HEVC/VP9/AV1 decoding, Qt/GTK chooser tests (32 cases), timer regression (3 cases) and network-location actions (14 cases using local mocks). The actual PackageKit backend installs/removes fixture RPMs and rejects removal that would also remove a dependent. Ordinary upgrades from the earlier native `1.fc41` and `1.fc45` candidates pass.

Live Preview workers run as UID 1000 with SELinux enforcing, seccomp mode 2, no new privileges, no effective capabilities, a separate network namespace and enforced 512 MiB/no-swap/32-task/one-CPU limits. The five private FFmpeg libraries are observed mapped without a runtime library-path override. Reinstallation and removal preserve original user configuration and stock Dolphin files; no package-owned paths remain after removal.

All 31 required build suites pass under the native Fedora 41 kernel; all 91 Python tool regressions pass. QA clients alone statically include the QtTest 6.8.3 diagnostic formatter needed with newer QtTest; assertions/timeouts and installed product code are unchanged. Headless KWin crashes before application startup on Fedora 45, so the successful native Wayland checks use Weston/Pixman. The initial Fedora 43/45 GUI timeouts are resolved in the [follow-up diagnosis](validation/2026-11-27-fedora-gui-timeout-diagnosis.json): cold icon reads through rotating-disk backing layers delayed startup on 43; the old GUI controller navigated away with an empty clipboard on 45. A standalone SSD test image and condition-based clipboard/selection checks pass five cold runs per target with the original 20-second bounds and unchanged RPM. Fedora 43/44 Python GTK clients initially lacked xlib-2.0.typelib; installing the official gobject-introspection QA dependency fixes Gtk import and all native cases. Raw earlier failures are retained.

This is an unsigned local validated candidate, not a published official release. Complete interactive GNOME/Plasma sessions, physical USB/optical/encrypted storage and audio/GPU hardware, live SMB/SFTP servers, browser/Virtual Machine Manager chooser clients, every arbitrary input/command, other architectures, Atomic variants and releases outside 41–45 remain untested. The older separate-RPM results below are historical and do not describe the current private-FFmpeg strategy.

## Historical separate-RPM compatibility and validation

Fedora and Debian share the functional FFmpeg floor **7.1.1 or newer** within the
applicable native library ABI family. RPM keeps actual system-library SONAME and
symbol requirements; it accepts either Fedora's split FFmpeg libraries or the
combined `ffmpeg-libs` provider at a compatible version. It does not add another
repository, pin an exact patch release, bundle system libraries or downgrade them.

The intended Fedora baseline uses glibc 2.40, Qt 6.8 and the FFmpeg 7 ABI family.
The staging gate rejects newer glibc/Qt imports or another FFmpeg ABI in a Fedora
41 payload. The initial Fedora 41 Live ISO can contain older libraries; normal
Fedora 41 repository dependency resolution supplies compatible updates without
upgrading to another Fedora release. Compilation on newer Fedora releases remains
possible explicitly, using their native library ABIs. A change of library ABI can
require a separately built RPM from the same application source; it does not make
support for Fedora 41 exclusive or require installing its libraries on newer OSes.

The corrected [Fedora 41 candidate](validation/2026-11-26-fedora41.json) passes
all 29 required component suites, 91 Python tool regressions and all 40 installed
Preview integration cases. Actual ELF requirements use Qt 6.8, glibc symbols no
newer than 2.38 and the FFmpeg 7 library ABI family. Application C++/Rust source
is unchanged by this baseline correction.

The disposable guest starts with the original Fedora 41 Qt 6.7.2/KConfig 6.7.0
libraries. Normal DNF dependency resolution installs Qt 6.8.3 and KConfig 6.18.0
from Fedora 41 repositories; glibc remains 2.40 and the systemd user manager remains
256.7. Before adding test clients, the ordinary-user installed checker passes all
21 ELF files and five addons with weak dependencies disabled. A real worker has
seccomp mode 2, `NoNewPrivs=1`, zero effective capabilities and the required 512 MiB
memory/no-swap/32-task/one-CPU limits, with SELinux enforcing. Headless Wayland,
Qt/GTK chooser and reinstall/remove checks pass. Three synthetic configuration
files survive first installation; the dependency-installed stock Dolphin is then
marked user-owned and its 365 files remain unchanged through reinstall/removal.
All 645 application-owned paths disappear on removal.

The successful native RPM build initially used RPM's default cleanup, which
removed its new object tree and per-case logs after `%check`. The complete
successful build/check stdout and immutable source/package receipts are retained.
The current driver fixes future retention with `--noclean`; an actual native RPM
probe verifies that its object file survives. The binary bundle retains the exact
source/driver snapshot that produced it, before this cleanup-only driver fix.
The previous Fedora 45 cache and both SDK/download environments remain intact.

Chooser test clients from the existing Qt 6.8.2 build run against Fedora Qt 6.8.3
and the exact installed native provider/private libraries; their chooser source
matches the frozen target. Preview's existing driver uses a mapped DejaVu fixture
font path and a private-library path for its deliberately relocated negative
sandbox fixture. Independent installed startup/live-worker checks use native
RPATH. These are test fixtures, not application changes. Coverage remains
headless/offscreen/Xvfb; interactive GNOME/Plasma, physical storage, live SMB/SFTP
and browser/Virtual Machine Manager chooser clients are unverified.

The [earlier Fedora 45 validation](validation/2026-11-26-fedora45.json) remains
historical evidence for that target only. Its passing results do not certify
Fedora 41. The baseline correction records its own exact artifacts and results.

## Distribution roadmap

The user's requested order is:

1. Build and test the Fedora package; finish this task with the observed results
   and remaining coverage limits.
2. Implement and test native Arch packaging in a separate task.
3. Consolidate Debian/RPM/Arch orchestration into one maintained build interface
   with a shared source/version authority and target-specific dependencies and
   tests. That interface will build per target; it will not imply a single
   binary compatible with every Linux distribution or desktop environment.

The Fedora build reuses the existing component staging/payload checks and shares
installed-runtime verification with Debian. The Arch builder and unified
three-format orchestrator are deferred.

## PackageKit removal compatibility

The installer resolves the exact installed name/version/architecture before
removing a package described by a local file. It first requests removal without
dependents. DNF rejects that mode; only for its explicit unsupported-mode error,
the client simulates the transaction and requires a nonempty plan containing
only the exact requested package. Additional packages, changed identities and
authorization failures stop the operation. Autoremove remains disabled and
trusted-transaction flags remain enabled.
