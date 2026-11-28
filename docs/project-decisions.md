# Approved project decisions

Approved by the project founder on 2026-11-25 and updated on 2026-11-28, Africa/Tunis. These decisions guide
future work and release preparation. Changes require an explicit user instruction.

Publication status: local preparation may create checked review copies, initial
local commits and curated release attachments when explicitly requested by the
founder. This local preparation is now authorized; remote creation, transfer to
GitHub and public release publication remain separate owner-controlled actions.
A candidate date or repository URL does not establish a public release.
Historical receipts retain the exact identities/hashes of their tested files.

## Identity and product description

- The product is **Winix Explorer**. Its founder and developer is **JokanderX**.
  Preserve the original Dolphin developers and other contributors in credits,
  copyright notices and license records.
- The Debian package and public launch command are **`winix-explorer`**, consistent
  with `winix-copy` and `winix-desktop`. Use `sudo apt remove winix-explorer` for
  removal. The old `winixexplorer` package is replaced through Debian package
  relationships; internal settings/library/D-Bus identities and the compatibility
  executable retain existing integrations and user data.
- Describe the product as a Linux file manager built on KDE Dolphin, with an
  Explorer-inspired interface, improved everyday interaction and enhanced
  integrated Winix Preview. Describe capabilities users can use, rather than a
  list of internal addon names or unrelated applications.
- The canonical English summary and paragraphs, developer, project license,
  package name and application ID live in
  [AppStream metadata](../changes/additions/packaging/debian/org.winix.Explorer.metainfo.xml).
  The Debian builder reads its description and default maintainer name there.
  Keep the README and application About dialog consistent with this identity.
- The combined application is distributed under **GPL-3.0-or-later**. Keep every
  component's original notices and compatible licensing options; this decision
  does not replace third-party authorship or asset licenses.

## First public Beta identity — 2026-11-28

The founder approved the first public product version **0.1.0**, channel **Beta**,
dated 2026-11-28. This supersedes the former local first-release designation.
DEB uses `0.1.0~beta`; RPM uses version `0.1.0`, release `0.1.beta`. These are
package-manager encodings of the same product version and development channel.
All Winix-owned author/developer/publisher/maintainer fields use **JokanderX**,
with contact **abrt2551@gmail.com**. Preserve original third-party credits and
component-specific license notices.

Homepage: https://github.com/Winix-Project
Source: https://github.com/Winix-Project/winix-explorer
Issues: https://github.com/Winix-Project/winix-explorer/issues

Public package and launch names are `winix-explorer`, `winix-copy` and
`winix-desktop`. Existing private configuration, D-Bus and library identities
continue to preserve installed user data. Product descriptions are the exact
English paragraphs in canonical AppStream, shared by both package formats.

Prior Winix package archives are withdrawn and moved into the owner's desktop
`backapp` archive, with original locations and hashes recorded privately.
Historical development headings are normalized to pre-public numbering, e.g.
`0.3.1` to `0.0.31`; actual old binary versions and hashes remain truthful.
The existing mandatory release checks remain required for the new binaries.

## Release authority and rebuilding

- The 2026-11-25 local pre-public development bundle is labeled **0.0.10**
  in the development chronology. Its actual old archives used `0.1.0`; that
  immutable binary evidence is preserved in the local backup archive. The
  first public Beta identity above supersedes its former official designation.
- The first AppStream release entry owns the application/package version and date.
  The pinned Dolphin base keeps its own upstream version.
- Use **`python3 -B tools/release.py`** to build an official release. Its checked
  source snapshot, isolated build and runtime environments, required test policy,
  installed application checks, Preview sandbox checks and package lifecycle checks
  form one maintained process. Lower-level builders are development tools.
- Keep the package, matching source, build inputs, receipts, validation report and
  checksums together. A required failure blocks approval. A CI candidate with
  omitted desktop checks is not an approved desktop release. Record allowed skips
  and coverage limits exactly.
- Resume unchanged runs through the workflow's checkpoints. Following a failed
  run, source corrections require its explicit refresh mode or a new run; approved
  bundles remain immutable. Replacing the official artifact requires authorization,
  as given for the first-release refresh with the three dependency corrections.
- Publishing, workstation installation and changing desktop defaults are separate
  actions. Building a package does not imply performing them. Desktop integration
  choices remain independently opt-in.

## Ubuntu compatibility update, 2026-11-26

The founder authorized fixing modern Ubuntu compatibility using the most
appropriate implementation and testing the resulting package. Future DEB builds
carry a private, pinned FFmpeg 7.1.5 decode runtime for the Preview worker.
The complete library source, license and build recipe accompany it inside the
same DEB. Winix is responsible for updating this private copy; distribution
updates continue to maintain system libraries. This supersedes the system-only
FFmpeg policy below for the combined DEB. Standalone/system-library builds retain their existing policy; the shared
Fedora RPM follows the later policy below.

Package installation uses PackageKit 1.x's system D-Bus service directly, with
the same polkit authorization, trusted-repository installation and local-file
installation semantics. The Qt wrapper's changing SONAME is not a runtime
requirement. Do not bundle glibc, Qt, KDE, display drivers or the PackageKit daemon.

The target remains one DEB for Debian 13 and Ubuntu 25.04 onward on amd64.
Success on specific releases establishes bounded evidence, not a guarantee for
unreleased systems. The approved 2026-11-25 bundle remains immutable; a corrected
candidate is not a replacement official release until its workflow passes.

## Historical system FFmpeg compatibility

Approved on 2026-11-25: use **FFmpeg 7.1.1 or later** as the functional runtime
minimum for the tested ABI family: `libavcodec61`, `libavformat61`, `libavutil59`,
`libswscale8` and `libswresample5`. Generate `>= 7:7.1.1` dependencies for these
libraries in future full-package builds. Keep using system libraries; lowering
the minimum does not install, bundle or force a downgrade to FFmpeg 7.1.1.

The minimum records application compatibility. Distribution maintainers and
users manage system-library security updates; do not raise this compatibility
floor merely to mirror the development machine's security patch revision.
Preserve the [compatibility experiment](ffmpeg-7.1.1-compatibility-review.md),
including its known common media limitation and security observations. Other
library ABI families and unrelated dependencies need their own verification.

## Distribution support baseline

Confirmed by the founder on 2026-11-26: the intended support baseline is
**Fedora 41 and Ubuntu 25.04, or newer**, alongside Debian 13. Build the Fedora
baseline package inside Fedora 41 with its compatible repository updates. Select
a newer native target explicitly; a successful Fedora 45 build does not establish
Fedora 41 compatibility. Preserve the approved public Qt API/private-ABI fixes,
the shared FFmpeg 7.1.1 functional floor and the private sandbox helper.

Use minimum requirements for compatible libraries, not exact development-machine
patch versions. Preserve actual ELF SONAME/version requirements. Supporting the
baseline does not install its system libraries into a newer distribution; ABI
family changes can require another native package from the same source. Verify
each claimed target, including sandbox resource limits, before calling its
package supported. Do not weaken metadata around an incompatible binary.

## Installer metadata limitation

Discover 6.3.6's local Debian package view does not read the embedded AppStream
developer and project license. Its generic PackageKit resource returns an empty
author; PackageKit 1.3.1's APT detail handler supplies `unknown` for the license.
Consequently that view can show Unknown author/Unknown license despite correct
installed metadata. Do not claim a package rebuild fixes those header fields or
add nonstandard Debian fields as a workaround. Verify AppStream, Debian description
and the installed application's credits/license instead. See
[the package guide](packaging.md#product-metadata-and-local-installers).

## Shared Fedora RPM baseline

Authorized on 2026-11-26: produce one x86_64 binary RPM for Fedora 41 through 45,
compiled on updated Fedora 41. Bundle the pinned five FFmpeg 7.1.5 libraries
privately for Preview and distribute their matching source and license notices.
Keep glibc, libstdc++, Qt, KDE, graphics drivers and system services supplied by
Fedora. Use PackageKit's stable system D-Bus API instead of its changing Qt
wrapper ABI. Winix maintains security updates for its private FFmpeg copy.

This supersedes per-release native RPM outputs as the intended distribution
strategy. Preserve those historical candidates and test evidence. Validate the
same binary checksum on all five targets, with SELinux enforcing and Preview's
sandbox/resource limits enabled. Record actual successes and uncovered cases;
build success alone does not establish runtime support.

The [2026-11-26 validation](validation/2026-11-26-fedora-unified-rpm.json) remains the engineering candidate receipt. The later [2026-11-28 Beta receipt](release-validation-20261128.md) records the newly named final DEB/RPM and their separate completed matrix. Neither receipt certifies every application function or untested hardware/desktop session.
