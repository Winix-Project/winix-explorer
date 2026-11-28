# Private Bubblewrap runtime

Winix Preview builds **Bubblewrap 0.13.1** from the unmodified upstream source
archive included in [the source tree](../winixpreview/vendor/bubblewrap/README.md).
The release URL, SHA-256 and license are recorded in its
[provenance](../winixpreview/vendor/bubblewrap/source.json). No distribution-specific
Bubblewrap binary package is downloaded for the application runtime.

## Build and installation

The [CMake recipe](../winixpreview/cmake/Bubblewrap.cmake) verifies the archive,
uses Meson and Ninja without network dependency downloads, enables PIE and SELinux
support and retains upstream kernel compatibility fallbacks. Build prerequisites
include `meson`, `ninja-build`, `libcap-dev` and `libselinux1-dev` on Debian.
The application keeps normal generated shared-library dependencies, including
the helper's libc, libcap and SELinux requirements. One source archive does not
imply one executable supports every architecture or distribution.

The installed layout is:

```text
/usr/libexec/winixpreview/winixpreview-worker
/usr/libexec/winixpreview/winixpreview-bwrap
```

The launcher selects `winixpreview-bwrap` beside its trusted worker and never
searches PATH for a replacement. Missing executables produce a preview error;
there is no unsandboxed fallback. Build-tree tests use the same adjacent layout.
The Debian payload validator requires the private executable as a regular
mode-0755 ELF file and rejects `/usr/bin/bwrap` in the application package.

The full Debian builder removes the external `bubblewrap` dependency only because
the helper is mandatory in its payload. Host build/release isolation still uses
the host's separately maintained Bubblewrap; this change does not update it.
The system's Bubblewrap package and other applications keep their normal paths.

## AppArmor lifecycle

The full Debian package owns `/etc/apparmor.d/winix-preview-bwrap` as a conffile.
Its uniquely named profile grants user-namespace creation only to the installed
private helper path. Installation and upgrade load it when AppArmor's policy
interface and parser are available. Removal unloads only that named profile;
normal removal retains the conffile and purge deletes it. The original template
is installed under `/usr/share/winixpreview/apparmor/`.

No system profile, global sysctl or setuid permission is changed. The existing
network/PID/IPC/user isolation, read-only mounts, pinned input descriptor,
capability drop, nested-user-namespace restriction, worker seccomp filter and
systemd resource limits remain in effect.

Standalone builds install the generated profile as data, without loading host
policies. A distribution packager must install and load a policy appropriate for
its chosen prefix and security policy. Fedora SELinux support is compiled in;
that alone is not a Fedora package or full Fedora compatibility certificate.

## Verification and updates

Run the normal Preview CTest suites, including `bubblewrap-version`, then its
integration suite in a real systemd user session. Integration regressions verify
that a PATH-provided `bwrap` is ignored and an incomplete private runtime fails
closed. Check the installed executable's version, policy load/unload, complete
archive manifests, reinstall/remove/purge and coexistence with the system tool.
Do not count namespace-limited CI results as complete desktop verification.

Winix releases carry updates for this private copy. Track upstream security
advisories, review source/license changes, update the pinned archive and both
enforced hashes, and rerun these checks before shipping an update. Existing
official application archives are unchanged by a source update and must be
replaced only through the approved release workflow.
