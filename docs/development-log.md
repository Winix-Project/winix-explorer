# Development log

Current public preparation: **0.1.0 Beta / experimental**. Dated entries below
record local development, failed attempts and subsequent corrections. Their
historical “official” labels do not establish public publication. Use the
[current README](../README.md) and [project decisions](project-decisions.md)
for present identity and status; later validation applies only to its exact
artifact. Raw workstation/operation logs and personal profiles stay local.

## 2026-11-28 15:32:58 — Replace the Dolphin context-menu reference screenshot

Time zone: Africa/Tunis (24-hour time).

**Reason and change:** the founder updates the supplied context-menu-before
capture and explicitly requests replacing/removing the old image. Visually
review the new capture, verify its JPEG metadata, then atomically replace
`docs/images/screenshots/dolphin-context-menu.jpg` with the new original bytes.
The old public image is overwritten; no duplicate or old-image backup is added.
Update its approved digest and review timestamp in `tools/approved-artwork.json`.
The README keeps its existing image path, caption, full-width vertical layout
and before/after order. Other screenshots and their approvals remain unchanged.

**Verification and scope:** source/copy SHA-256 values match and the new file is
669310 bytes. The source original is unchanged; no image generation, cropping,
redaction or rescaling is applied. Public-source/image/link checking passes
756 files and 273 local links with zero errors; scoped whitespace
checks pass and the local review inventory is refreshed.
This is a static asset replacement; no new code tests or application rebuild
are needed. A private receipt records old/new digests under
`work/qa-github-preparation-20261128/screenshots/context-menu-replacement/`.
No source export, Git staging, commit, remote operation or upload occurs. The
protected historical Word review is untouched. No Git revision exists yet.

## 2026-11-28 15:30:32 — Stack README screenshots at full content width

Time zone: Africa/Tunis (24-hour time).

**Reason and result:** the founder explicitly chooses vertical screenshot
comparisons: before first, then after, with a separate caption and full content
width in each relevant section. Replace the three two-column image tables in
`README.md` with standalone Markdown images. Interface and DOCX comparisons use
fourth-level before/after captions under their existing third-level headings;
the Context Menu section uses third-level captions. Details and This PC remain
standalone full-width illustrations. Ordinary feature/package tables are retained.
No fixed pixel width, side-by-side image table, collapsed section or slider is
introduced.

**Verification and scope:** a structural check confirms all eight image
references remain present and ordered, with before preceding after for each
comparison, and no image remains inside a table. Every image still matches its
approved SHA-256; screenshot pixels and source files are unchanged. The public-source/link checker passes 756 files and
273 local links with zero errors; scoped whitespace checks pass. The local
vertical gallery is rendered and visually inspected at desktop/mobile widths
of 1200 and 420 pixels respectively, with document width equal to viewport width
in both previews. This is local image-layout QA, not a hosted GitHub claim. No application behavior,
package, image approval digest, Git index, remote or public upload changes.
Current checks and refreshed review inventory are kept under ignored
`work/qa-github-preparation-20261128/screenshots/vertical-layout/`.
No Git revision exists yet; this is local README presentation work.

## 2026-11-28 15:29:08 — Integrate the eight reviewed screenshots after the founder replaces the flagged input

Time zone: Africa/Tunis (24-hour time).

**Authorization and input correction:** the founder replaces the flagged folder
reference and requests using the updated image. Its new bytes are visually
reviewed; the readable recovery-code thumbnail is absent. This resolves the
pending image-handling step above. Use all eight supplied captures as provided;
retain visible account/path/storage/tab labels rather than silently redacting
or regenerating the interface. Original input files remain unchanged. The
private completed image plan records previous and current source hashes without
transcribing credential values.

**Files and presentation:** copy eight JPEGs into `docs/images/screenshots/` with
descriptive English names and no byte or resolution changes (1920 × 1080 each;
3,533,045 bytes combined). `README.md` presents the folder interface and context
menus as before/after pairs, adds the DOCX information/interactive Preview pair
inside Winix Preview, then shows the Details/checksum pane and This PC dashboard
at section width. Captions and alt text describe the actual views. The image
folder's README records placement and provenance. The founder subsequently asks
about stacked images versus pairs/sliders; that is a layout discussion, so the
current layout remains unchanged pending an execution instruction.

**Publication boundary:** register exact final screenshot hashes in
`tools/approved-artwork.json`; retain the earlier review rules for other artwork.
`tools/check-public-source.py::jpeg_metadata_errors` permits standard JFIF, ICC
and Adobe marker data and rejects EXIF/XMP/IPTC, comments, unknown application
metadata and malformed/truncated headers. The screenshot allowlist accepts only
reviewed PNG/JPEG paths; other media remains rejected. Add JPEG metadata
regression coverage, declare JPG files binary in `.gitattributes`, and align
`docs/privacy.md`, `docs/repository-content.md` and `docs/releasing.md` with the
specific reviewed screenshot set. The protected historical Word review is not
opened, hashed, modified or removed.

**Observed checks:** all **103 Python tool tests pass**. Public-source checking
accepts the eight exact reviewed captures with zero errors; local image links
resolve and scoped whitespace checks pass. Original/source-copy hashes match.
A local HTML gallery reflecting the README's image tables and standalone images
is rendered with headless Firefox and visually inspected: comparisons fit the
desktop preview and the two standalone illustrations occupy section width.
This is local gallery QA, not a hosted GitHub or mobile-rendering claim. The
initial Firefox attempt timed out with an unprepared profile; the subsequent
isolated profile/render succeeds. Its private logs and rendered gallery remain
under the task's ignored screenshot QA directory.

**Scope:** no application behavior/build, package promotion, source export, Git
staging/commit, remote change, upload or public publishing occurs. This work uses
file copies rather than AI image generation or image retouching. Refresh the
local publication inventory after all documentation updates. No Git revision
exists yet.

## 2026-11-28 15:22:01 — Prepare reviewed README screenshot support; image handling pending

Time zone: Africa/Tunis (24-hour time).

**Reason and authorization:** the founder supplies eight named JPEG captures for
local README integration, requesting descriptive names and context-appropriate
before/after comparisons. All eight are visually inspected. The folder-before
capture visibly includes a recovery-code thumbnail; the context-before capture
shows its filename, not the codes themselves. Other captures show workstation
names, local storage labels and a personal tab caption. No sensitive values are
transcribed into the record. The founder is asked how the publication copies
should be redacted; their clarification question is answered. No screenshot has
yet been copied into the proposed public tree or altered.

**Work completed independently:** prepare a local README layout with interface,
context-menu and DOCX preview comparisons, a Details/checksum illustration and a
This PC illustration. Proposed English filenames live under
`docs/images/screenshots/`; originals remain unchanged. Extend
`tools/check-public-source.py::check` to admit only named PNG screenshots with
matching privacy-review digests in `tools/approved-artwork.json`, while retaining
rejection of other unreviewed media. `png_metadata_errors` rejects invalid or
truncated PNG structure, private text/EXIF chunks, missing end and trailing data.
Three publication regressions cover approved/changed bytes, forbidden metadata
and unrelated images. All **17 publication tests pass**; the pre-image public
source check also passes. No live behavior or screenshot/publication approval is
inferred from those tests.

**Pending scope:** obtain the founder's image-handling choice, prepare and
visually verify the publication copies, register only their final digests,
install the README layout, align the privacy/content guides and refresh the
local file inventory. Before-copies, the source hash/name plan, draft layout and
verification receipts remain under ignored
`work/qa-github-preparation-20261128/screenshots/`. No source export, Git staging,
commit, remote operation or upload occurs. The historical Word review remains
untouched. No Git revision exists yet.

## 2026-11-28 14:43:46 — Present the public README around the main product features

Time zone: Africa/Tunis (24-hour time).

**Reason and wording:** the founder rejects release-preparation bookkeeping in
the product introduction and requests clear package availability, future Arch
support, independent sorting/grouping, interactive Preview, application defaults
and a dedicated This PC section. Replace the long preparation paragraph with
`Version: 0.1.0 Beta`. The Linux availability section says the release will include
DEB/RPM packages and identifies Arch Linux as planned for a later release.
Technical historical package evidence stays in its detailed guides.

**Maintained files:** `README.md` now has equal second-level headings for What
you can do, Independent sorting and grouping, Winix Preview, This PC, Use Winix
from other applications and Linux availability. Preview has a format/interaction
table covering Word DOC/DOCX, PowerPoint PPT/PPTX, PDF, Excel XLS/XLSX, common and
additional images, text/code/Markdown, EPUB/comics, archives, video/audio, fonts
and hex. Describe continuous scrolling, worksheet tabs, fit, pointer zoom and
panning, preserving read-only/static/cached-formula and decoder-availability
limits. This PC covers folders, storage/free space, virtual letters, device
actions, network locations and existing encrypted-volume registration. Headings
provide natural places for the founder's forthcoming screenshots; no image or
broken image placeholder is added.

**Behavioral basis:** inspect the existing host's independent `setGroupRole`,
`setSortRole` and model comparator, plus `RibbonIntegrationTest::independentGrouping`.
The documented examples group by Type and sort within groups by Name/Size, or
group by Date modified and sort by Name. Align `features.md` and correct the
stale `ribbon/README.md` sentence that incorrectly coupled the two criteria.
Preview formats/controls follow its maintained format guide, reader declarations
and integration fixtures. Application integration distinguishes default folder
handling from the optional shared Open/Save picker. Telegram attachment workflows
are conditional on the application's supported desktop routing, not claimed as
an independently rerun Telegram test.

**Observed checks and scope:** the 14 publication regressions pass. The public
source checker passes 747 files and 260 local Markdown links with zero errors;
scoped `git diff --check` passes. The README retains the canonical product
paragraphs verbatim and all requested feature headings have the same level.
These are documentation changes: no feature implementation, application rebuild,
runtime revalidation, package promotion, screenshot publication, source export,
Git staging/commit, remote change or upload is performed. The historical Word
review remains untouched. Private before-copies, diffs and results are retained
under `work/qa-github-preparation-20261128/readme-feature-revision/`. Refresh the
local review inventory after this wording update. No Git revision exists yet.

## 2026-11-28 14:22:09 — Prepare the GitHub source and README for founder review

Time zone: Africa/Tunis (24-hour time).

**Reason and resulting behavior:** the founder asks for final documentation and
repository preparation while retaining all files locally until they have read
it. The README now uses the canonical English product paragraphs, current
0.1.0 Beta identity, feature entry points, build instructions and bounded
Debian/Ubuntu/Fedora evidence. CHANGELOG describes the unreleased public Beta;
it no longer announces the old local package as the current public release.
Package, build, feature, identity, contribution, security, desktop-integration,
licensing and release guides agree about current targets and private FFmpeg.
Older candidate failures and system-FFmpeg experiments are explicitly historical.
The approved contact and source/issue identities remain canonical metadata.

**Public/local boundary and implementation:** add `docs/repository-content.md`.
Extend `.gitignore` and `.gitattributes` for local packages, VM images, compiler
outputs, credentials, logs and superseded editorial references, preserving the
pinned host patch, Bubblewrap archive, product templates and attribution.
`tools/public_source.py::private` rejects these paths even if force-added;
`.env.example` is allowed but still passes credential checks. Two new publication
regressions verify forced-index rejection before reading private bytes and a
safe environment example. The existing local Git index is left unchanged.
GitHub configuration retains read-only permissions and pinned actions, adds
per-ref concurrency and a 120-minute bound, and updates bug/feature/security
contact and PR entry points. No GitHub release/publishing job is added.

**History and privacy:** preserve historical validation JSON files and binary
identities/hashes. Redact workstation volume labels/device names in the public
cleanup history; its original text remains in the ignored before-copy. Reattach
two detached historical log headings to their original bodies. The protected
historical Word review is not opened, read, rendered, hashed, modified or removed.
No new product screenshots are included.

**Observed verification:** the full Python tool suite passes **99/99**; public
source validation passes without errors; actionlint **1.7.12** passes;
`appstreamcli validate --no-net` succeeds with one pedantic hint; the CI release
plan resolves version 0.1.0 / development / 2026-11-28 without starting a build.
A fresh reconstruction verifies pinned inputs and produces **980 files**. It
retains the existing patch's 105 whitespace warnings. Comparing the current
local build mirror finds seven differing files (metadata, PackageKit client/tests,
service-menu installer and Copy settings/test); that generated mirror is not
modified during this review while package preparation runs separately. This is
not a claim that the old local build represents the new source.

**Review artifacts and limits:** the maintained [review receipt](validation/2026-11-28-github-source-review.json)
records scope. Exact source inventory/hashes, checks, before-copies and a reading
report stay under ignored `work/qa-github-preparation-20261128/`. No source export,
file transfer, Git staging, commit, remote change, upload, publication or host
installation is performed by this task. Concurrent package work has separate
artifacts and checks; its future results must not be inferred from this review.
No Git revision exists yet. Rerun the source inventory after concurrent edits
and before any authorized export or publication.

## 2026-11-27 18:17 — NTFS filesystem condition blocks remaining QA cleanup

Time zone: Africa/Tunis (24-hour time).

**Observed result:** the user authorized administrator authentication to finish
removing the previously identified QA data. Authentication succeeded. Ordinary
`mount -o remount,rw` independently failed for both identified local NTFS
archive partitions, with `Volume is dirty and "force" flag is not set`.
Both mounts remain read-only; no additional test files were deleted. The prior
74,384,351,232-byte cleanup on the local Linux build volume remains complete; approximately 30.4 GB
of the planned data remains on these two NTFS volumes.

**Read-only diagnosis:** `ntfsfix --no-action` on each device returned 1 and reported
`$MFTMirr does not match $MFT (record 3)`, followed by a remount Input/output error.
This was explicitly a no-action run: the utility's simulated correction/journal
messages do not mean a repair was written. No force mount, driver workaround,
dirty-flag clearing, journal reset or filesystem repair was performed. A repair
would affect the entire volumes, including unrelated important files, and is
outside the requested QA-file deletion scope. The kernel NTFS3 documentation
advises against force mounting a dirty volume; Windows chkdsk is the appropriate
full filesystem checking/repair route after arranging that separate operation.

**Verification and receipts:** all 937 protected source/deliverable hashes still
match. Both remaining named QA directories and all eight dependent
QA disks still exist. Details are in the local
`work/qa-storage-cleanup-20261127/cleanup-report.json` and
`ntfs-readonly-diagnostics.json` under the Explorer project. No new product code,
installation, runtime change or commit was made. No credential is stored in the
receipts or development logs.

## 2026-11-27 18:14 — Retire temporary QA/build environments to reclaim storage

Time zone: Africa/Tunis (24-hour time).

**Reason and authorization:** the user explicitly requested removal of nonessential
build/test environments, temporary VM images and backups while preserving primary
code and important final deliverables. The historical backup was explicitly in
scope after clarification.

**Completed storage cleanup:** permanently removed the four discussed directories
on the external Linux build volume: `WinixCopy-qa`, `WinixDesktop-builds`,
`WinixExplorer-builds` and `WinixExplorer-backups` (including the 2026-11-22 full
backup). Deletion used exact inspected paths with `rm --one-file-system`; no
nested mounts or running QEMU guests were present. Available space increased by
74,384,351,232 bytes. The retired SDK roots and base images must be freshly
recreated/reprovisioned before old QA orchestration commands can run again.

**Preserved and verified:** canonical source, final DEB/RPM/source delivery bundles
and existing project QA receipts remain. Before/after SHA-256 verification passed
for all 937 selected source/deliverable files, with no missing or changed files.
A small local receipt retains 108 image/source metadata and checksum files plus
the inspected disk dependency inventory. It is stored at
the private `cleanup-report.json` for that historical task.
The protected historical command-review Word document in the project was not
opened, verified, modified or deleted. No application installation, code change,
compatibility re-certification or commit was performed.

**Remaining OS blocker:** two named QA directories and eight directly
dependent temporary WinixCopy QA disks remain on local archive volumes.
Both NTFS3 filesystems are mounted read-only. Ordinary deletion returned EROFS;
normal UDisks unmount was denied by system authorization and passwordless sudo
is unavailable. Neither mount was changed; no forced mount or filesystem repair
was attempted. These retained dependent disks have lost their retired backing
images and cannot boot until rebuilt. `mount-blocker.json` beside the receipt
records the exact authorization error. Approximately 30.4 GB of the planned
cleanup remains on these two filesystems.

## 2026-11-27 11:34 — Diagnose and fix the Fedora 43/45 GUI timeout mechanisms

Time zone: Africa/Tunis (24-hour time).

**Reason and scope:** the user requires an actual diagnosis and correction before considering the shared RPM ready. A successful retry alone did not identify the earlier failures. Preserve the failed attempts and the original Fedora 41–45 full-matrix receipt, then reproduce both mechanisms with the identical `winix-explorer-0.1.0-3.x86_64.rpm`, SHA-256 `09134e4808809119b396c35d4908115a7538b624781e1ce6802a473b685841c3`. No compiled application/library code, runtime dependency metadata, source RPM or RPM payload changes; no host application installation, signing, publication or commit is performed.

**Fedora 43 reproduction and environmental correction:** the instrumented original controller reproduces the same 20-second visible-window timeout. Its process-wait sampling finds 120 of 121 samples in `folio_wait_bit_common` or `read_extent_buffer_pages`. GDB's main-thread stack is `access` → `QFileInfo::exists` → KDE icon-theme/icon-loader lookup, while the guest reports severe I/O pressure without memory pressure. The writable overlay was local SSD, but three backing images remained on the rotating disk. Stop this disposable guest, flatten the complete virtual filesystem to a standalone SSD qcow2, and verify `qemu-img compare` reports identical contents and `qemu-img info` shows no external backing file. Keep 1536 MiB RAM, two vCPUs, the same application and the 20-second controller deadline. All five subsequent cold runs pass startup, copy, F2 rename, cut/move and permanent delete, with visible-window times **3.007, 3.998, 2.088, 1.248 and 1.238 seconds**. Guest kernel cache and host image cache are evicted before each run. This diagnoses storage latency in the test fixture; it does not claim a library ABI or application deadlock correction.

**Fedora 45 reproduction and controller correction:** the original controller sees the source window, sends Ctrl+A/C, then navigates and pastes even though the clipboard has no owner. Every observed clipboard sample after Ctrl+C remains empty until the copy deadline. At the failure GDB shows a normal responsive Qt event loop, and the screenshot shows the empty destination. The controller has never established a valid file selection/copy before expecting Paste to create a file. A controlled fixture publishes the file 2.3 seconds after the window becomes visible: the old controller fails copy, while the corrected one waits three selection attempts and passes all operations. A cold run on the original backed disk needs eight attempts and also passes.

**Maintained test changes:** `tools/gui_test_support.py` provides bounded waits, exact-URI clipboard checks and selection retries. `tools/check-gui-file-operations.py` focuses the file view, verifies the destination title, checks the clipboard/selection before copying, F2, Cut and Delete, and selects the moved filename explicitly before deleting rather than relying on late automatic selection. Preserve all original byte checks, the cut MIME flag and original source-file protection. Retain the 20-second deadlines; do not turn a missing selection into a successful transfer. Record phase timings, force Qt console logging and capture clipboard/window state, wait channel and I/O/memory pressure on failure. `tests/test_gui_file_operations.py` adds six regressions for delayed listing, empty/stale/wrong/multiple clipboard data, application exit and navigation readiness. The complete Python tool suite passes **97/97**.

**Final verification:** keep Fedora 45 on the original externally backed disk so the controller change is isolated from the Fedora 43 storage correction. Clear its guest kernel cache before each run. All five full file-operation runs pass, with window times **5.539, 0.831, 0.636, 0.656 and 0.630 seconds**. Both targets retain ordinary UID 1000 execution; no preload, library-path replacement, skip, deadline extension or product rebuild is used. Both scratch guests shut down after testing. Preserve original prepared/saved test images and raw old/new evidence under `work/qa-fedora-gui-races-20261127/`.

**Receipts and limits:** [the diagnosis receipt](validation/2026-11-27-fedora-gui-timeout-diagnosis.json) records reproduced failures, corrective controls, ten successful cold runs, QA source hashes and unchanged RPM bytes. The shared bundle adds matching follow-up QA source and a diagnosis report; the original source RPM/build receipt remain their frozen inputs. Update the older validation's previously unconfirmed observations with the follow-up resolution while preserving their initial assessment. The original full five-release tests and their GNOME/Plasma, physical hardware, live network and client-coverage limits remain in force; this task adds focused GUI diagnosis rather than new hardware certification.

## 2026-11-27 00:29 — Complete one Fedora 41–45 RPM with identical-file validation

Time zone: Africa/Tunis (24-hour time).

**Reason and result:** fulfill the authorized one-file Fedora request using updated Fedora 41 as the real minimum build environment. The final `winix-explorer-0.1.0-3.x86_64.rpm` has SHA-256 `09134e4808809119b396c35d4908115a7538b624781e1ce6802a473b685841c3` and passes the selected runtime/lifecycle checks on all five native Fedora 41–45 KVM guests. No workstation installation, signing, publication or commit is performed. The prior Debian and separate native RPM bundles are preserved.

**Implementation:** `tools/fedora-stage.py`, `tools/bundled_ffmpeg.py`, the Fedora builder/dependency list and `packaging/fedora/winix-explorer.spec.in` stage pinned FFmpeg 7.1.5 privately for Preview, with source/notices. Keep Qt, KDE, glibc, libstdc++, dav1d, drivers and system services supplied by Fedora. Remove inherited LTO only for the private FFmpeg build after the recorded libswscale assembly-link failure; retain other optimization/hardening flags. Release 3 has no per-Fedora suffix and upgrades the earlier 1.fc41/1.fc45 packages normally. The Qt D-Bus PackageKit client avoids the changing Qt wrapper ABI. The newly corrected removal controller resolves the exact installed ID and simulates only DNF's explicit unsupported allow_deps=false mode; it refuses other packages in the plan and never enables autoremove. Its unit suite passes 15 cases and all five real PackageKit backends pass the dependent-removal guard.

**Validation:** all 31 required suites pass in the Fedora 41 SDK under its native kernel with default inotify; 91 Python packaging/publication regressions pass. On each of Fedora 41, 42, 43, 44 and 45 the exact same RPM passes 26 ELF checks, five-addon loading, RPM payload verification, X11 copy/F2/cut/move/delete, 40 Preview integrations without skips, four modern codec fixtures, native Wayland startup, 32 Qt/GTK chooser cases, the three-case autoactivation timer regression, 14 mocked network-location cases, real PackageKit installation/removal plus dependent protection, reinstall/removal and preservation of three existing profile fixtures and stock Dolphin hashes. No owned payload paths remain after removal. Each real Preview worker retains UID 1000, enforcing SELinux, seccomp 2, NoNewPrivs, zero effective caps, separate netns and 512 MiB/no-swap/32-task/one-CPU systemd controls; private FFmpeg mappings are observed without a product runtime override.

**Failures retained and resolved:** earlier candidate 2 passed core runtime/Preview but failed PackageKit removal because DNF requires allow_deps=true. The installed-ID/simulated-plan implementation fixes the actual failure. Newer QtTest lacks an internal 6.8.3 diagnostic formatter: `tools/fixtures/qtest-diagnostics-compat.cpp` is statically linked into QA executables only, preserving assertions/timeouts and leaving the installed product untouched. KWin crashes before Winix startup under headless Fedora 45; isolated Weston/Pixman provides the successful native Wayland probe on every target. Failed KWin attempts altered disposable shortcut configuration: final tests start from preserved prepared guest baselines rather than rewriting expected hashes. Initial GUI automation timed out on copy (45) and visible-window discovery (43); identical independent checks and complete target reruns passed without RPM/checker/timeout changes. Causes remain unconfirmed. Python GTK QA clients on 43/44 lacked xlib-2.0.typelib; the official gobject-introspection package fixes import and native tests, without product dependency changes. Regenerable task staging duplicates were removed to make room for retained guest evidence; object caches, source, packages and raw test logs are preserved. The shared host's inotify quota was exhausted and an earlier polling workaround failed; default inotify tests pass under the native guest kernel without changing production network code or host limits. A resume bookkeeping fix retains older RPM artifacts in history rather than counting them as new output; the equivalent move was applied to the live build. That driver-only maintenance edit postdates the frozen source snapshot; its receipt still identifies the exact frozen inputs and supports fresh-source rebuilds.

**Final publication checks:** 742 proposed public files and 284 Markdown links checked without errors; changed task files pass whitespace checks. Matching frozen input receipts and compiled source are verified, with only the documented driver housekeeping and completion documentation differing afterward.

**Evidence and limits:** [machine-readable validation](validation/2026-11-26-fedora-unified-rpm.json), matching local `work/packages/fedora-compatible-x86_64/` bundle and private `work/qa-fedora-unified-20261126/` raw logs retain the positive and failed attempts. Full interactive GNOME/Plasma, physical storage/audio/GPU hardware, live SMB/SFTP, browser/virt-manager chooser clients, every command/arbitrary input, other architectures, Atomic and releases outside 41–45 are not certified. Fedora repository signatures remain checked. The task-specific VMs are shut down after testing and their verified writable layers returned to external storage; unrelated VMs/processes remain untouched. The final Fedora 44 raw save exhausted external space; its incomplete duplicate was removed while retaining the original SSD layer. Lossless qcow2 compression then passed image checks and virtual-content comparison before deleting the temporary SSD copy. This storage cleanup changes no tested RPM bytes.

## 2026-11-26 21:56 — Prepare one Fedora 41–45 RPM on the oldest supported baseline

Time zone: Africa/Tunis (24-hour time).

**Reason and implementation:** the user requests a single binary rather than
separate native packages. `fedora-stage.py` builds the pinned private FFmpeg
runtime before staging; `bundled_ffmpeg.py` accepts Fedora's bzip2 SONAME.
`build-fedora-package.py` enforces Fedora 41 and records the intended five
versions. The RPM spec removes system FFmpeg requirements, filters only private
ELF dependencies and keeps native Qt/KDE/glibc and PackageKit services. The
FFmpeg source archive, licenses and reproducible recipe accompany the payload.
Build dependencies use Fedora's `libdav1d-devel` name. Existing release bundles
and unrelated virtual machines are preserved. No commit is available.

**Build findings and correction:** Fedora RPM exports `-flto=auto` even though
FFmpeg LTO was not configured. The libswscale link failed with unresolved
inline-assembly constants `mask24l`/`mask24b`. `build_environment()` strips only
LTO/fat-LTO flags for the private FFmpeg subprocesses, preserving other hardening
and optimization flags, and records the effective flags in the build-cache
fingerprint. RPM release 2 sorts above the previous `1.fc41`/`1.fc45` candidates
so normal package upgrades work without a forced downgrade.

**Verification in progress:** the initial packaging tool suite passes 91 tests.
All seven components and the 31 required suites subsequently passed in the
Fedora 41 SDK on a native Fedora 41 KVM kernel. A shared-host run exhausted the
host's inotify quota (D-Bus/KDirWatch reported EMFILE); a polling attempt also
failed. The identical network-location executable passed 14/14 with native
inotify inside the VM. No host sysctl or production network code was changed.

The first RPM passed 26-ELF/five-addon checks, interactive X11 copy/F2/cut/move/
delete, 40 Preview cases, four media codecs and enforcing-SELinux sandbox probes
on Fedora 41 and 45. It was not accepted as complete: live removal exposed DNF's
unsupported allowDeps=false mode, QtTest 6.8.3 QA clients referenced a diagnostic
helper absent from newer QtTest, and the headless KWin compositor crashed without
a render device. The latter was confirmed as a KWin core dump; Weston/Pixman
then passed native Wayland startup on Fedora 45.

Add WinixPackageKit::Removal in transaction.h/cpp, used by the service-menu
installer: resolve exact installed identity, attempt restrictive removal, and
only on DNF's explicit unsupported-mode result simulate before permitting the
verified sole-target transaction. Empty/extra/changed-architecture plans and
authorization denial fail closed, with autoremove disabled. The new unit cases
pass 15/15 and the native PackageKit leaf-package removal probe succeeds.

The portable QA clients link a formatting-only QtTest 6.8.3 diagnostic helper
from tools/fixtures/qtest-diagnostics-compat.cpp. Assertions, predicates and
timeouts are unchanged; the tested application receives no shim or preload.
Use isolated HOME/XDG paths and a private D-Bus for the software Wayland
compositor so the harness preserves the synthetic user-preference baseline.
Final RPM revision 3 and all five exact-file runtime validations remain pending;
subsequent evidence will record the final checksum, results and limits.

## 2026-11-26 21:34 — Resolve the F2 automation failure without rebuilding the DEB

The previously unresolved F2 result was caused by the QA input tool. A temporary,
local-only Qt application event filter recorded the old xdotool's F2 event with
`AltModifier`, rather than an unmodified F2. Ubuntu 26.04 has xkb-data 2.46-2;
26.10 has 2.48-1. Both supplied xdotool/libxdo 3.20160805.1. The
[upstream fix](https://github.com/jordansissel/xdotool/releases/tag/v4.20251130.1)
explicitly documents extra Alt modifiers for function keys on xkeyboard-config
2.46. Its [follow-up release](https://github.com/jordansissel/xdotool/releases/tag/v4.20260303.1)
also corrects XSendEvent modifier masks and short typing delays.

Built a private QA-only xdotool 4.20260303.1 from upstream commit
`d37c16111dbe38ea29194f20ac9de03cff8dfc1c`, source archive SHA256
`c1f971a384da588eb99ca0755fc4300316d49c1e612537e3f1de52215e104fa3`.
Build dependencies were added only to the disposable SDK copy; the `make static`
target embeds libxdo in the QA executable and uses system X11 libraries. No
system xdotool installation or application dependency was replaced.

With that tool, the diagnostic trace records `NoModifier` and the non-ambiguous
`renamefile` F2 action. Fresh, uninstrumented GUI checks then passed copy, F2
rename, clipboard cut, move and permanent delete on both Ubuntu 26.04 and 26.10.
All 523 installed regular payload-file hashes still match the same DEB SHA256
`a757146daba37aab4bea880a420ce2be31eb4dc1204238333e0ad30bdf65d61e`. No application code or binary was changed and the package was not rebuilt.

Added `tools/check-gui-file-operations.py` as the maintained isolated Xvfb/private
D-Bus/temporary-profile smoke test, with an explicit xdotool path and a minimum
version guard. The old version is rejected with exit 2 as a QA prerequisite
error before application launch. The fixed tool completes the full check with
exit 0 on both modern targets. `tools/qa-xdotool.json` pins the QA source and
revision. Reproduce on an installed test system with Xvfb, xauth, Openbox and
xclip using:

```sh
python3 -B tools/check-gui-file-operations.py --xdotool /path/to/xdotool.static --output-dir work/gui-file-operations
```

The QA tool source can be built from the pinned archive using `make -j4 static`
with a C compiler, pkg-config and development packages for X11, Xtst, Xinerama
and xkbcommon. It is not shipped in the DEB. The event-trace source and raw
before/after logs remain local QA evidence. Updated the compatibility note and
machine-readable validation to remove the obsolete unresolved-F2 limitation;
full desktop-session, hardware and other previously stated limits remain.
The added runner was exercised end-to-end on both modern targets and its old
input-tool rejection checked. No new commit was made.

## 2026-11-26 20:09 — One DEB compatibility candidate for modern Ubuntu

Reason: the unchanged approved Debian archive could not resolve FFmpeg 61/61/59/8/5 or PackageKitQt ABI 1 on Ubuntu 26.04/26.10. The founder authorized an implementation using the most appropriate approach. This changes the combined DEB's runtime policy; the approved 2026-11-25 bundle and workstation installation remain unchanged.

Implementation:

- `tools/bundled-ffmpeg.json` pins FFmpeg 7.1.5 to SHA256 `de668509caf9e35e3cd162473441fdb29538c6d96ed080292b3cf9e6fc5d558f`. Its upstream detached signature was verified against `FCF986EA15E6E293A5644F10B4322F04D67658D8`. `tools/bundled_ffmpeg.py` builds shared decode libraries without network protocols, devices, encoders or muxers, retaining local files, native decoders and system dav1d. It validates the small external dependency set, installs five SONAME files privately and includes full unmodified corresponding library source, LGPL notices and the configure recipe in the DEB. Winix must maintain security updates for this private copy.
- `tools/build-debian-package.py` builds/copies that runtime, treats its verified SONAMEs as self-provided for dependency calculation and explicitly requires the system PackageKit daemon and `qt6-wayland`. `winixpreview/CMakeLists.txt` gives only the worker the private search path; each FFmpeg DSO receives a private RUNPATH through patchelf. No global loader configuration or GUI-wide library-path override is installed. Build dependencies now include nasm, patchelf and the necessary decoder/compression development packages; PackageKitQt development headers are unnecessary.
- Canonical `changes/additions/src/packagekit/transaction.*` implements asynchronous PackageKit 1.x CreateTransaction, signal subscription before invocation, interactive hints, progress, terminal error handling and daemon-disconnection handling. The main package-install KJob and service-menu installer now use it. Repository install/removal retains the OnlyTrusted flag; local-file installation retains its previous flag. System polkit continues to authorize operations. The service-menu path resolves local details before removal. Corresponding upstream CMake changes are reconstructed through `changes/patches/winixexplorer-host.patch.xz`. The RPM spec declares the system daemon for the shared implementation; no RPM was rebuilt or certified in this task.
- `src/kitemviews/kitemlistcontroller.cpp` preserves a negative logical drag-hover activation delay as timer state, stops a pending timer when disabled and never passes a negative interval to QTimer. This prevents Qt 6.10+ converting disabled behavior into a 1 ms timer. See the [Qt interval contract](https://doc.qt.io/qt-6/qtimer.html#interval-prop). A focused controller regression and the new D-Bus transaction test are required by `tools/release-policy.json` (31 suites total).
- `tools/installed_runtime.py` uses a private session bus fixture without unrelated desktop activation. `winixpreview/tests/integration.py` copies the real core dependency beside the deliberately relocated inspector so the missing-sandbox assertion reaches its intended error without imposing a library-path override on ordinary installed-runtime tests. This changes QA setup, not production sandbox restrictions.

Validation and artifact:

- Candidate: `work/packages/ubuntu-compatible-amd64/winix-explorer_0.1.0_amd64.deb`, SHA256 `a757146daba37aab4bea880a420ce2be31eb4dc1204238333e0ad30bdf65d61e`. It is a development compatibility candidate, not an official replacement release. Use the normal `python3 -B tools/release.py` workflow before any official successor designation. The approved archive still hashes to `bf3a52d3ba674b60369c4198e1825596ab1e54a88afd32ea66faad4d80942213`.
- The identical candidate was installed in disposable KVM Ubuntu 25.04, 25.10, 26.04 and 26.10 guests. Every guest matched all 523 regular payload-file hashes, resolved all 26 ELF payloads, loaded all five addons, passed 40 Preview integration tests without skips and launched under virtual KWin Wayland. Isolated empty-status signed APT metadata also resolves the same archive for all four releases.
- Ubuntu 26.04/26.10 additionally passed real GUI copy, Ribbon Rename, cut/move and permanent delete with fixture-byte checks; H.264, HEVC, VP9 and AV1 decoding; the actual PackageKit daemon's install/remove operations on a disposable package; and 16 chooser unit, 4 settings and 12 native Qt/GTK chooser cases per guest. Interactive desktop polkit prompts were not exercised: the package-operation fixture ran as root.
- Root observation of ordinary UID-1000 Preview workers verified seccomp mode 2, NoNewPrivs, no effective capabilities, a separate network namespace and the existing memory/swap/task/CPU limits. Reinstall/remove/purge preserved three preference files and stock Dolphin data; removal retained only the expected AppArmor conffile and purge removed every owned regular file. The focused disabled-timer regression passed with installed Qt 6.10.2 and 6.11.2 as well as the Debian 13 SDK.
- All 91 Python tool tests passed. All 31 required component suites passed with seven already-allowed case skips, detailed in the [machine-readable report](validation/2026-11-26-ubuntu-deb-compatibility-fix.json). The host patch was reconstructed from verified pinned inputs and its effective CMake/controller/test files compared byte-for-byte. Public source and whitespace checks accompany the final report.

Coverage and unsuccessful probes:

The synthetic F2 sequence still did not initiate rename in Xvfb, while Ribbon Rename and a direct inline-rename Qt test passed. Activation/focus and a separate shortcut probe were investigated; a trial Ribbon action-association change did not improve the result and was fully reverted. No shortcut fix or full keyboard certification is claimed. Manual verification in a complete desktop session remains necessary. Full interactive GNOME/Plasma sessions, physical devices/audio/GPU drivers, live SMB/SFTP, browser/virt-manager chooser clients and future distribution releases remain outside this validation. Debian 13 supplied the build/component-test baseline; this candidate was not installed on the workstation or a fresh Debian guest.

QA retries, VM logs and private screenshots stay under the local ignored QA directory. The relocation fixture initially lacked its core library; the GUI harness initially lacked reliable activation/focus; and an added payload-hash variable initially shadowed the lifecycle preference baseline. Those harness errors were corrected and affected checks rerun. Raw attempts are retained. Disposable guest storage tuning was restored before runtime checks. No personal browser profile, workstation desktop default, personal data outside the project, or unrelated VM was modified. This working-tree change has no new commit.

## 2026-11-26 19:06 — Test the unchanged DEB across Ubuntu library generations

Time zone: Africa/Tunis (24-hour time).

**Reason and scope:** the founder asks to test the latest identical DEB on Ubuntu
25.04 through the latest available release and identify actual blockers before
further portability changes. Subsequently prioritize newer releases, discontinue
DistroSea, use virtual machines, and delete the temporary Brave Codex profile.
Do not rebuild/repack the archive or change application code, dependencies,
desktop defaults, the approved release bundle, or the protected Word artifact.

**Observed results:** Ubuntu 25.04/plucky and 25.10/questing resolve the unchanged
0.1.0 DEB successfully. Both actual KVM installations pass installed startup,
all five addons, all 21 ELF dependencies, native KWin/Wayland startup and all
40 Preview integration tests without skips, subject to the fixture corrections
recorded below for 25.10. The 25.10 installed GUI passes copy, rename, cut/move and
permanent deletion on synthetic files, with content/preservation assertions.
Reinstall/remove/purge preserve three configuration fixtures and 149 stock
Dolphin data files; purge leaves no application regular files. A privileged
observer verifies an ordinary-user worker's seccomp mode 2, NoNewPrivs=1,
CapEff=0, separate network namespace and 512 MiB/no-swap/32-task/one-CPU limits.
The worker/session sandbox sources match the frozen official package inputs.

Ubuntu 26.04/resolute and 26.10/stonking fail actual APT dependency solving against
fresh signed official release/updates/security indexes, with independent empty
package states. All six missing direct requirements are the five FFmpeg 7
library packages and libpackagekitqt6-1. ELF inspection confirms imports from the
worker and the main/chooser/service-menu executables respectively. These are
recorded as repository blockers, not as booted-desktop test results. No current
Qt-private-ABI failure is claimed. The package SHA-256 remains
bf3a52d3ba674b60369c4198e1825596ab1e54a88afd32ea66faad4d80942213.

**Fixture corrections and retained failures:** the 25.10 installed checker passes
its runtime assertions but initially fails temporary-profile cleanup at an
aborted portal FUSE mount. Rerun its unchanged assertions with the existing
restricted session-bus configuration. The initial GUI script retains rename
editor focus before Ctrl+X and pastes the old copy clipboard; explicitly leave
the editor, select the renamed item, and verify both the cut URI and cut MIME
flag before the successful rerun. Preserve first attempts. The first unprivileged
worker probe cannot inspect the non-dumpable worker, whose executable path is
/app/winixpreview-worker inside its namespace. The corrected privileged auditor
waits for filter installation; preserve the initial startup seccomp=0 observation
and verify source installs the filter before hello/input processing. No production
behavior or assertion is weakened. Do not promote the unresolved baseline GUI
attempt to a 25.04 move/delete pass; no further baseline tests run after the user
redirects effort to newer systems.

**Environment and cleanup:** use checksum-verified Canonical 25.04/25.10 cloud
images, isolated overlays on the external ext4 volume and loopback-only SSH
forwarding. Only disposable guest provisioning uses force-unsafe-io and temporary
ext4 nobarrier/commit=60; restore write barriers and sync before runtime tests.
No power-loss/performance behavior is certified. Shut down both owned guests and
retain images/evidence. Playwright MCP 0.0.86 controls a separate Brave Codex
profile during setup; the authenticated DistroSea flow is unfinished and no
site runtime test is counted. Stop its browser/server and delete that exact
profile at the founder's request; do not alter the personal Brave profile.

**Maintained evidence and limits:** update docs/ubuntu-mint-compatibility.md and
add docs/validation/2026-11-26-ubuntu-deb-matrix.json. Reproduction scripts,
APT states, input receipts and raw VM logs remain ignored under
work/qa-ubuntu-matrix-20261126/. Full GNOME/interactive Plasma, all GUI actions,
full chooser/browser/VM clients, live network storage, physical/optical/encrypted
devices, other architectures/distributions and future releases remain unverified.
This is a test result, not a new unified package or release approval. No commit
or publication is made. Final scoped whitespace and JSON assertions pass; the
public-source checker passes 728 files and 275 Markdown links after normalizing
synthetic guest-home paths in the public validation index. All eight immutable
release-bundle checksums pass. Both owned VM pidfiles disappear on shutdown and
the Codex browser profile is absent. Retain final-checks.json with the evidence.

## 2026-11-26 12:44 — Correct the Fedora support baseline to 41

Time zone: Africa/Tunis (24-hour time).

**Reason and authorization:** the founder corrects the intended baseline to Fedora
41 and Ubuntu 25.04 or newer and explicitly authorizes fixing the Fedora package.
The preceding Fedora 45 candidate is valid only for its recorded native target;
its successful checks do not complete the Fedora 41 support requirement. Preserve
that environment/build cache and the approved Debian bundle. Do not delete caches,
change desktop defaults or begin Arch/unified three-format work. No new signing
identity or official release is created by this compatibility correction.

**Implementation:** make the Fedora development builder default to 41, choose
release-specific work/output paths and require the actual build OS to match the
explicit `--target-fedora` selection. This prevents silently compiling the
baseline against newer libraries. Share the approved `7.1.1` FFmpeg functional
version with the Debian builder without changing Debian's generated epoch/bounds.
The RPM retains native ELF SONAME requirements and uses versioned alternatives
for Fedora's split FFmpeg libraries or the combined `ffmpeg-libs` provider, rather
than requiring one exact patch version or adding a repository. Build against
Fedora 41's Qt 6.8.3, KDE Frameworks 6.18 and FFmpeg 7.1.2 repository packages.
Add a payload gate rejecting imports newer than glibc 2.40/Qt 6.8 or a different
FFmpeg SONAME family in a Fedora 41 build. The initial Live ISO's older installed
libraries alone do not describe all libraries available within Fedora 41.

The RPM's inherited explicit systemd floor changes from 257 to 256 as a candidate
policy: production launcher options exist in systemd 256, but actual delegated
memory/swap/task/CPU controls and the full Preview integrations must pass on that
target before acceptance. Do not remove sandbox restrictions or claim an untested
dependency change works. Record observed build/runtime results below when complete.
Prepare a separate checksum-verified official Fedora 41 OCI filesystem; use
Fedora's signed archive packages only. Keep all large material on the task-owned
external ext4 volume. Existing Fedora 45/native object files are not reused as
Fedora 41 objects; retain and reuse verified source/download material where valid.

**Cache preservation and early checks:** add explicit `--resume` and reviewed
`--refresh-source` modes to the Fedora builder. Verify the old frozen source and
native toolchain, retain old archives/spec/state/runtime/test evidence in history,
refresh only changed checked inputs and use RPM's supported `--noprep` on that
verified prepared tree, retaining the automatic RPM build directory as well.
Rerun every normal build/install/check/package stage; do not short-circuit
verification. Existing native objects and CMake caches remain in place. Real ELF
regressions accept the baseline ABI and reject imported glibc 2.44, Qt 6.11 and
FFmpeg 9 SONAMEs as a Fedora 41 payload. Source-refresh regressions retain an
object cache, remove deleted owned source and reject outside source mutations.
All **91 Python tool tests pass** and the source-publication check passes across
**726 files** before the native build. No application C++ behavior is changed at
this checkpoint.

Keep Fedora's component SDK staging at a stable path, recreating an empty stage
there for each run. A random temporary include/library prefix would unnecessarily
invalidate dependent Preview compile commands on every resume. Retain an
interrupted stage separately and preserve all native objects/CMake directories.
After the first host compilation, checkpoint the coordinator while its current
CMake command finishes, then refresh the checked recipe and resume against the
same native cache. This exercises actual incremental reuse before final packaging;
the checkpoint is not recorded as a passing build or skipped verification.

**Successful package and cleanup correction, 13:31:** all 29 required suites pass
and RPM writes both Fedora 41 artifacts. One first cold startup test had reached
its unchanged deadline; all seven cases then pass in an unchanged focused run,
and the complete required matrix passes on rerun. The 326 completed host/Experience
objects were reused during checked recipe refresh (325 unchanged; one generated
icon resource rebuilt). No C++/Rust application source change was needed.

The successful RPM 4.20 invocation then executes its default implicit `rmbuild`
cleanup and removes the new Fedora 41 compilation tree, including per-case matrix
logs. Preserve the independent successful stdout, input archive/manifest, both
packages and prior failure/runtime history. Correct the driver to pass `--noclean`
for future builds and verify that option with an actual small native RPM. The
existing Fedora 45 cache and both SDK/download environments remain intact. Do not
repeat a full application compilation solely to repopulate a disposable cache.
Re-extract the exact checked source and runtime payload for installed verification;
record this limitation honestly instead of claiming the removed object cache or
final per-case logs still exist. The current binary/source bundle retains the
driver version that produced it; the later retention-only driver fix does not
change application bytes or its verified runtime dependency floor.

**Final installed verification, 13:49:** native Fedora 41 dependency installation succeeds
from original Qt 6.7.2/KConfig 6.7.0. DNF resolves Qt 6.8.3/KConfig 6.18.0 and
FFmpeg 7.1.2 within Fedora 41, while glibc remains 2.40-3 and the real user manager
remains systemd 256.7. All 21 installed ELF checks and five addons pass before
additional test fixtures are installed. The exact RPM passes all 40 Preview
integrations, all three chooser suites and headless Weston 14.0.1 Wayland startup.
An independent worker has seccomp mode 2, NoNewPrivs=1, no effective capabilities,
512 MiB memory, no swap, 32 tasks and one CPU quota. SELinux remains enforcing.

Reinstall and normal DNF removal pass. Three synthetic configuration files retain
their hashes through first installation. Record the dependency-installed Dolphin
baseline afterwards and explicitly mark its packages user-owned; its 365 files
and the three fixtures remain unchanged through runtime tests/reinstall/removal.
All 645 application-owned paths disappear on removal. Compatible existing Qt
6.8.2 chooser test clients run on Fedora Qt 6.8.3 with exact matching chooser source
and the installed native provider/private libraries; this avoids recompiling the
application solely to recreate test clients removed by RPM cleanup. The native
29-suite matrix itself ran and passed before cleanup. Retain stdout as its
successful evidence; do not claim removed per-case logs or a zero skip count.

All 91 final Python tool tests pass. The current retention-only driver fix is
verified by an actual native RPM 4.20 build with --noclean: its compiled object
survives successful packaging. Preserve the original binary/source artifact pair,
matching source manifest and the later driver correction separately. The current
application C++/Rust inputs match the earlier tested source; the compatibility
correction changes build/packaging policy and checks. The maintained
[Fedora 41 validation index](validation/2026-11-26-fedora41.json) and bundle under
`work/packages/fedora41-x86_64/` record exact hashes, client provenance, source and
cache limitations. Repeat final public-source/whitespace/bundle and immutable
Debian checksum checks after documentation. Shut down only the task-owned guest,
compositor and local cache server after evidence collection. Keep interactive
GNOME/Plasma, privileged physical storage, live SMB/SFTP, browser/VM clients and
unverified ABI variants outside this certificate. Arch and unified three-format
orchestration remain deferred. No commit revision or online publication exists.

## 2026-11-26 10:31 — Build and test the first Fedora candidate

Time zone: Africa/Tunis (24-hour time).

**Authorization and order:** the founder requests native package building now, beginning with Fedora only. Complete the Fedora build/testing task before a separate Arch task; a later third task will consolidate the Debian/RPM/Arch interface. Keep the existing canonical application version/date and the approved Debian bundle. This task authorizes disposable build/test environments, not online publication or workstation installation. There is no HEAD revision in this initial working repository; source manifests and archive hashes identify the tested inputs.

**Implementation and reproducibility:** add `packaging/fedora/winix-explorer.spec.in`, `tools/fedora-build-dependencies.txt`, `tools/build-fedora-package.py` and `tools/fedora-stage.py`. Render product identity/version/description from AppStream, package the checked public inventory plus the freshly reconstructed pinned host, build the seven existing component projects with Fedora-native development packages and private DESTDIRs, retain runtime-only files and third-party/Rust notices, and run the existing required component matrix from RPM's `%check`. Generate both runtime/source RPMs, the matching input archive, a hash manifest, package environment versions and checksums. Refuse existing artifacts and publish a source archive only after complete successful creation. The initial wrapper deliberately targets Fedora 45 x86_64 and remains a development builder, outside the Debian-only official `release.py` approval workflow.

**Runtime checks and documentation:** extract the unchanged installed-runtime body from `check-debian-install.py` into `installed_runtime.py`; retain Debian's package-query wrapper and add `check-fedora-install.py` using native RPM queries. Both wrappers verify library resolution, launcher/metadata/private-helper identity and all five addon mappings in disposable ordinary-user profiles. Add the Fedora build/runtime guide and three-task roadmap, linked from the existing package guide. Fedora keeps the existing private helper and restrictions; Debian AppArmor hooks are not installed into Fedora. Actual SELinux/systemd sandbox runtime requires a separate guest test.

**Initial checks and environment:** all 83 pre-existing Python tool tests pass after sharing runtime verification. Three added source-archive regressions exercise exact bytes/normalized ownership, private-state exclusion, symlink-escape rejection with no partial artifact, and immutable existing output. Public-source checking passes before the new documentation. Bootstrap the official Fedora 45 x86_64 OCI manifest/layer with SHA-256 verification in a task-owned external ext4 directory. Prepare a separate official Fedora Cloud 45 image; its checksum list has a verified signature from Fedora 45 key `4F50A6114CD5C6976A7F1179655A4B02F577861E`. Exact commands, container/image provenance and attempt logs live under ignored `work/qa-fedora-20261126/`. Native dependency resolution corrects Debian-style assumptions to Fedora's `plasma-breeze-qt6` and `PackageKit-Qt6-devel`. Build and runtime results will be recorded below when completed; an interrupted attempt is not a passing package.

**ImageMagick portability:** Fedora's native package provides `libMagickWand-7.Q16HDRI.so.10`; the existing Preview CMake recipe searched for non-HDRI Q16 and forced the corresponding compile definitions. Replace that discovery with the `MagickWand>=7` pkg-config imported target, retaining the existing rendering code and resource/sandbox limits. A native Debian 13 CMake compile/link/pixel-export probe passes against ImageMagick 7.1.1 with HDRI=0, quantum=16, red=255 and alpha=255. Run the corresponding Fedora probe after provisioning. All 86 Python tool tests (including the three new archive cases) pass before the native build.

**Native build corrections, 11:10:** resolve the real Fedora package names `golang-github-evanw-esbuild`, `kio-extras` and `libgs`; add `cmake(KF6SyntaxHighlighting)` for Preview's development headers. Fedora installs FFmpeg headers below `include/ffmpeg`; add that standard suffix to Preview's existing architecture-aware header search. Keep the Debian search and the existing system-library policy. All seven component projects, Office engines and the private sandbox helper compile on the native Fedora toolchain. Reuse only the checksum/lockfile-verified Cargo source archive/index cache from the prior Debian build; compile every native object anew. Rust license collection uses Fedora RPM's complete `%license` file list, including notices under both `share/doc` and `share/licenses`.

**Target policy and incremental verification:** the common payload checker initially required Debian's active AppArmor conffile on Fedora. Add an explicit `require_apparmor` parameter, defaulting to the existing Debian requirement; Fedora omits only that conffile. Keep the required private sandbox executable, its regular-file/mode checks, all addon/worker requirements, permission/link checks, Qt private ABI and copy-relocation rejection. A regression verifies that omitting the conffile is accepted only for the SELinux target and never permits a missing private helper. All **87** Python tool tests pass. The native staged runtime passes all shared checks across **21 ELF files**. Preserve failed attempts, refresh the checked source archive and synchronize every source file by hash before resuming the full RPM build/install/check/package stages with RPM 6's documented `--noprep`; do not use `--short-circuit` or omit `%check`. Package creation and installed guest/lifecycle results remain pending at this checkpoint.

**Required test environment and template compatibility, 11:34:** the Fedora OCI image sets `%_install_langs en_US`, omitting the Arabic KIO catalog required by the existing localization regression. Enable all installation languages only in the disposable builder and reinstall Fedora's signed `kf6-kio-doc` with documentation enabled. The targeted Arabic test then passes without changing its assertion. Add explicit `kf6-kio-doc` and `kio-extras` build requirements and an early catalog check in `fedora-stage.py`; document minimal-container language preparation and Mock's network option. Installing `kio-extras` supplies the image thumbnail creator and resolves the live icon-selection check. Continue application checks as an ordinary build user.

The remaining real creation failure reports the directory resource `:/kio5/newfile-templates/.source/EmptyDir` when requesting a text document. The newer KIO directory template points to that folder, while the inherited `WinixExplorerNewFileMenuPrivate::fillMenu()` recognized directories only through the old lowercase `emptydir` marker. It incorrectly selected the directory entry as `m_firstFileEntry`. In canonical `changes/additions/src/winixexplorernewfilemenu.cpp`, identify `Directory.desktop` by file identity and retain the existing marker fallback. This keeps folder creation out of the default-file slot across both KIO layouts. The changed source remains a reconstructible canonical addition; the consolidated host patch stays unchanged. Update the effective source copies used for validation. Improve the existing creation test's error/rejection diagnostics while retaining its required file-created signal and filename/editor assertions. The native Fedora regression passes with the rebuilt private library loaded from the runtime stage. Build the same correction in a separate clone of the approved Debian build cache and test it with a separate runtime stage; approved source/build/package directories remain read-only. The subsequent complete RPM matrix and installed tests remain the final authority.

**Final build and isolated runtime, 12:05:** the native runtime RPM and source RPM build successfully. All **29 required suites pass**, with **seven existing explicitly permitted case skips** and no failed suite. The archive inspection passes canonical identity/description/license, root ownership, permissions, private-library filtering, relative public launcher and runtime-only contents across **645 paths**. The runtime RPM is `winix-explorer-0.1.0-1.fc45.x86_64.rpm`, SHA-256 `86e8ddc377c183007e2179534d069bb9d681897efd3caf69abdbcb7e41f61a72`; the source RPM SHA-256 is `4471d2aef27ea05c6f32def9b903988e481ee2b909a6fd79287be1fb11b67c30`. Both use the checked matching archive and its **1,701-file** input manifest. A separate clean Fedora runtime installs the exact local candidate with weak dependencies disabled, then the ordinary-user installed checker passes **21 ELF files and all five addons**, help commands, authors/license and public/desktop launchers. Library search uses the installed RPATH without environment overrides.

**Guest execution and sandbox:** the exact RPM also installs through DNF in a disposable Fedora Cloud 45 guest with kernel `7.2.11-300.fc45.x86_64`, systemd `262-3.fc45`, SELinux enforcing and an ordinary user. Weston `15.0.1` headless Wayland startup loads all five addons and Qt's Wayland platform. All **40 installed Preview integrations pass with no skips** using the real delegated systemd user manager. Separately inspect an actual installed viewer's worker without a library-path override: `NoNewPrivs=1`, seccomp mode 2, no effective capabilities, `memory.max=536870912`, `memory.swap.max=0`, `pids.max=32` and `cpu.max=100000 100000`. SELinux stays enforcing throughout. The MagickWand compile/link/pixel probe also passes natively on Fedora Q16 HDRI=1; the separate Debian Q16 HDRI=0 probe and rebuilt new-file-template regression pass. The approved Debian bundle's eight checksums remain valid.

**Chooser and lifecycle:** run the frozen `changes/additions/src/filechooser/tests/run-tests.py` with the installed provider/private plugins and isolated Xvfb. Unit/settings/native suites pass **16/4/12 QtTest results**, with no failures or skips, including Qt/GTK Open, Save, directory/cancel and D-Bus activation of the installed provider. The relocated test fixture requires a sibling link to the installed integration helper and mappings for its original library/source paths; these mappings do not modify the application. Fedora GTK client introspection additionally requires `gobject-introspection` for `xlib-2.0.typelib`. Retain the initial missing-helper/typelib fixture failures separately, then run the unchanged suites successfully. The Preview driver maps its existing DejaVu test-font path to Fedora's actual font and supplies the private library directory for the deliberately relocated negative sandbox fixture; independent installed and live-worker checks need neither library override nor product workaround.

Normal DNF install, reinstall and remove pass. Verify the exact package with `rpm -V` after install/reinstall. All **375 stock Dolphin files and three synthetic configuration fixtures** retain their original SHA-256 after runtime tests, reinstall and removal; `rpm -V dolphin dolphin-libs` passes at every checkpoint. All **645 package-owned paths** are absent after removal. Folder defaults, Meta+E and chooser routing remain opt-in. The local development RPM is unsigned: the guide's install command disables only local-file signature checking while retaining Fedora repository signature checks.

**Delivery and practical limits:** retain the runtime/source RPMs, matching frozen source/spec/build environment, build receipt, archive/matrix/runtime/lifecycle reports and checksums in ignored `work/packages/fedora45-x86_64/`. The maintained [Fedora validation index](validation/2026-11-26-fedora45.json) identifies this verified development candidate; completion documentation can postdate the frozen source archive, with compiled inputs checked unchanged. Raw commands, failed attempts and final evidence remain under ignored `work/qa-fedora-20261126/`. Final source-publication/tool checks pass after the documentation update: **87 Python tests**, **725 checked public files**, no publication errors and no changed-file whitespace errors. This completes task 1 only. Arch packaging and the unified three-format interface remain deferred. Headless/offscreen/Xvfb results do not certify interactive GNOME/Plasma, physical storage, live SMB/SFTP, browser/Virtual Machine Manager clients, another Fedora release/architecture or an offline Mock rebuild. No workstation package installation, online publication, signing or official-release designation occurs. Task-owned guest/compositor/cache-server processes are shut down after evidence collection. No commit revision exists.

## 2026-11-26 10:16 — Schedule Ubuntu/GNOME integration gaps for 0.2.0

Time zone: Africa/Tunis (24-hour time).

**Request and scope:** record the Ubuntu 25.04 VM observations and the preceding analysis as deferred work under the existing `0.2.0` section of `TODO`. Add six tasks covering Recent Files/Recent Locations and their icons/history providers, missing system-drive Linux names, optical-drive letters and device names, network-location creation without KNetAttach, discoverable encrypted-drive command availability, and GNOME disk-management/system-information providers. The user authorizes backlog documentation only; the proposed providers and unavailable-command presentation still need design and runtime validation.

**Evidence and uncertainty:** the previous read-only review inspected the VM display and the owning paths in `changes/additions/assets/icons/icons.qrc`, `changes/additions/src/networkfolderwizard.cpp`, `this-pc/src/storage/driveletterdevices.cpp`, `this-pc/src/storage/driveletters.cpp`, `this-pc/src/storage/registeredvolumes.cpp`, `this-pc/src/views/thispcviewmenus.cpp`, `this-pc/src/views/thispcviewvolumes.cpp` and `this-pc/src/views/thispcmenuactions.cpp`. The relevant functions are `NetworkFolderWizard::service()`, `DriveLetterDevices::discover()/isDataVolume()`, `DriveLetters::displayName()`, `RegisteredVolumes::availableDevices()`, `ThisPcView::showBackgroundContextMenu()/manualEncryptedDevices()` and `ThisPc::createPartitionManagerAction()/createPropertiesAction()`. Guest-agent and SSH command access were unavailable. A temporary live/overlay root is a plausible explanation for the displayed 2.8 GiB System volume, not a verified mount diagnosis; Baloo's guest runtime state is also unverified. The tasks explicitly retain those checks instead of recording hypotheses as established defects.

**Verification and delivery:** review the six new entries under `0.2.0` and run `git diff --check -- TODO docs/development-log.md`. This is a documentation-only update to those two files; application code, context-menu behavior, the protected Word artifact, guest settings and release artifacts are unchanged. Runtime tests are deferred to implementation. No commit revision is created for this update.

## 2026-11-25 19:53 — Correct conffile path matching in the official removal gate

Time zone: Africa/Tunis (24-hour time).

**Observed failure and cause:** the fresh first-release workflow passes all 82 tool cases, 29 required suites, archive validation, installed startup/chooser, native Wayland and all 40 packaged Preview integrations. It then correctly leaves the managed AppArmor configuration after ordinary removal, but `preserved()` compares its relative package-manifest path against an absolute allowlist entry and rejects the expected file. Cleanup purges the test package. The run does not approve or replace any official archive.

**Correction and regression:** normalize the optional retained-conffile names for comparison in `tools/release_checks.py::preserved`, consistently with its existing normalization for filesystem lookup. Preserve original path spellings in the receipt and retain strict rejection of every other leftover. Add `test_removal_retains_only_the_named_conffile_with_either_path_spelling` in `tests/test_release.py`: both absolute/relative combinations pass only with the explicit named exception; ordinary purge semantics and an unrelated leftover still fail until the files are absent. Application code, package hooks, actual AppArmor behavior and required coverage are unchanged.

**Reproduction and final authority:** rerun the focused tool suite and source checker, then resume the failed workflow with its explicit `--resume --refresh-source` mode. It preserves the failed attempt in run history, freezes the corrected source, keeps compatible compilation material and recreates the runtime environment. Every required approval check runs again. The resulting bundle's exact source manifest, report and checksums remain the release authority; private completion receipts record the final observed counts and promotion. No commit revision exists.

## 2026-11-25 19:08 — Rebuild the first official 0.0.10 with all dependency corrections

Time zone: Africa/Tunis (24-hour time).

**Authorization and release identity:** the founder requests checking the current source, replacing earlier local official packages and retaining 0.1.0 as the first official version. They separately authorize updating the user-local installation. The current repository has no HEAD commit, tags or configured publication remote. Keep the single AppStream release dated 2026-11-25. Earlier local release designations are superseded; preserve actual development/test timestamps as evidence. Update the canonical release description, README, changelog, project decisions and validation index. Preserve the prior validation/index files and artifact digests in ignored `work/qa-official-refresh-20261125/`.

**Verified inputs and behavior:** inspect the owning sources before building: the reconstructible host patch uses public Qt startup APIs and PIC executables; runtime validation rejects Qt private imports and host/chooser copy relocations. `binary_dependencies()` supplies 7:7.1.1 for the five tested FFmpeg ABIs and retains normal dependency generation for other libraries. Preview builds and selects its adjacent private Bubblewrap 0.13.1 helper, fails closed when missing and packages its AppArmor conffile. The existing official/shared archives predate these changes. The local host has the Qt correction, while the local Preview runtime still needs updating.

**Reproducible validation and result authority:** run `python3 -B tools/release.py --jobs 3 --work-dir "$WINIX_RELEASE_WORK" --output-dir work/releases/0.1.0` (set `WINIX_RELEASE_WORK` to the task-owned external ext4 build directory recorded in the private receipt) from the ordinary Wayland user session. The external ext4 work directory avoids the nearly full home filesystem. All 29 policy suites, tool regressions, installed chooser/addon checks, real-session Preview and Wayland checks and lifecycle gates must pass before replacing the canonical bundle and shared copy. The exact checked source, package hashes, completed checks, permitted skips and completion time are owned by the resulting `release-report.json`, manifest and `SHA256SUMS`; the maintained validation index points to these instead of repeating obsolete hashes. A stopped run is not a release. No network publication or desktop-default change is authorized by this rebuild.

**Local installation and final receipts:** after successful verification, update the existing user-local runtime from the matching staged outputs with checksum-verified rollback copies. Preserve the development launcher's profile and integration choices; check an idle chooser provider before restarting it. Record exact file mappings/digests, loaded host/addons and private helper, Preview results and official/shared promotion checks in `work/qa-official-refresh-20261125/`. The release workflow's `installed_on_host: false` describes its disposable test environment; the separate local installation receipt describes this authorized user-local update. Remaining distribution/device/network and media-fixture limitations remain documented.

## 2026-11-25 18:54 — Bundle the private Bubblewrap 0.13.1 runtime

Time zone: Africa/Tunis (24-hour time).

**Authorization and scope:** the user requests proceeding with the private sandbox dependency update after reviewing coexistence, security maintenance and the single-source build approach. Integrate the source, launcher, full Debian packaging and checks. Keep the current AppStream version/date and all 11 recorded official/shared bundle files unchanged. Build a development candidate in the ignored QA directory; do not promote it as another official 0.1.0 release, publish it, change host packages or replace the user's local installation. No Git revision exists in this initial working repository; record archive/file SHA-256 values instead.

**Source and build:** ship the complete unmodified upstream `bubblewrap-0.13.1.tar.xz`, SHA-256 `0e85c8702248b8dd64144f594147553650cdd0e4c951690345faace79c217c4d`, under `winixpreview/vendor/bubblewrap/`, with provenance, original license texts and extracted source-file notices. `cmake/Bubblewrap.cmake` uses the official Meson/Ninja build, PIE, SELinux support and upstream kernel fallbacks. It performs no network fetch and installs only `winixpreview-bwrap` beside the worker, plus notices and the AppArmor template. Add Meson, Ninja, libcap and SELinux development packages to the common build dependency list. Extend the public-source checker with an exact, corruption-tested digest exception for this official source archive; all other unexpected binary archives remain rejected.

**Launcher and packaging:** `Session::startWorker()` resolves the private helper beside the trusted worker, checks its executable presence and fails closed when incomplete. It never selects system/PATH Bubblewrap. Keep all existing sandbox arguments, descriptor handling, seccomp rules, resource limits and deadlines. The full Debian builder requires the regular mode-0755 helper and owns only its path-specific AppArmor conffile. Its hooks load the policy on configure and unload only the named policy on remove/purge. Normal remove retains the conffile; purge removes it. `payload_files()` and archive checks now cover `/etc` as well as `/usr`; lifecycle validation explicitly distinguishes the retained conffile. Remove the external Bubblewrap runtime dependency, retain ELF-generated libc/libcap/SELinux requirements, reject `/usr/bin/bwrap` in the payload and stop copying a system Bubblewrap into the native Preview release check. Add an installed exact-version check and a required strict CMake version gate, including negative probes with the old system executable and a command that prints no version. Preserve the existing Qt fix and FFmpeg dependency floor.

**Application and upstream verification:** all **82** Python tool cases pass. All **29** required suites pass, with the same **7** documented existing case skips. The staged and packaged Preview integration runs each pass **40** cases, including PATH interception and missing-helper fail-closed regressions. Native upstream utilities, sandbox (69 TAP cases), runner, PID/user namespace and seccomp (6 cases) suites complete successfully; two optional cases remain skipped for unavailable mqueue/strace facilities. The nested-build `nodev` diagnostic and initially unavailable Python seccomp module are retained separately; final upstream runs use the native host and the test module from the disposable build filesystem. A concurrent packaged integration attempt hits the Word deadline; the complete serial rerun passes all 40, without relaxing production limits. Inspect a real initialized viewer worker: `NoNewPrivs=1`, `Seccomp=2`, zero effective capabilities, memory maximum 512 MiB, swap maximum zero, 32-task maximum and `cpu.max=100000 100000`.

**Ubuntu policy test:** create a disposable Ubuntu **25.04** cloud VM from an official SHA-256-verified image, with kernel **6.14.0-37-generic**, AppArmor **4.1.0~beta5** and user namespace restriction set to **1**. The unconfigured private helper fails at network namespace setup. Installing the packaged policy makes the same invocation pass, with read-only `/usr`, no `/home`, an isolated network namespace, zero effective capabilities, no-new-privileges and blocked nested user namespaces. Verify policy load, reinstall, remove/unload, retained conffile and purge, while the global restriction remains 1. Stop the transient VM and delete only its two task-owned test volumes; the user's original VMs remain shut off and unchanged. This certifies the tested helper/policy behavior, not the full Explorer dependency set on Ubuntu or Fedora. SELinux support is compiled; Fedora runtime policy remains unverified.

**Candidate and lifecycle evidence:** the development archive is **5715084 bytes**, SHA-256 `6a8c374757787525080e5a4d7477edc7bcd088e7a0383d5a8313dba417b7bbaa`, with **512** regular payload files, **21** ELF files and 85 Cargo notices. Its stripped private helper is **85320 bytes**. Complete archive ownership/mode/link/MD5/SHA-256 checks pass. Installed application/library resolution and all five addons pass, including native Wayland startup. Reinstall/remove/purge preserve two synthetic preferences and **149** stock Dolphin files; purge leaves zero package files. The host still reports `bubblewrap 0.11.0`. All official/shared before hashes match. Reproduce via the common builder and release checks, the Preview integration runner and the commands in [the dependency guide](bundled-bubblewrap.md); retain exact scripts, logs, the candidate and guest environment/policy results under `work/qa-bundled-bwrap-20261125/`. The maintained [validation record](validation/2026-11-25-bundled-bubblewrap.json) records scope and limitations. Public-source and scoped whitespace checks complete with this log update.

## 2026-11-25 18:31 — Adopt FFmpeg 7.1.1 as the functional package minimum

Time zone: Africa/Tunis (24-hour time).

**Authorization and policy:** after the isolated runtime comparison, the user explicitly requests transferring the lower minimum into the official build settings. They distinguish application compatibility from system-library security maintenance, which is handled by the distribution and user. This supersedes the initial adoption hold recorded below; retain those dated security observations as evidence without treating the development host's patch revision as the application compatibility floor. Record this policy in `docs/project-decisions.md`. Do not downgrade host libraries, change unrelated dependencies or overwrite the existing immutable official release bundle.

**Implementation:** `tools/build-debian-package.py` now declares `FFMPEG_MINIMUM = '7:7.1.1'` and the five verified SONAME mappings (`libavcodec` 61, `libavformat` 61, `libavutil` 59, `libswscale` 8 and `libswresample` 5). `binary_dependencies()` adds their local `debian/shlibs.local` entries before invoking `dpkg-shlibdeps`, which emits `>= 7:7.1.1` only for libraries actually linked. Keep the existing private-library ownership mappings, private Qt rejection and other ordinary/explicit dependency generation intact. This uses Debian's normal build-local override mechanism instead of editing a finished dependency string. Update `docs/packaging.md`, the deferred distro note and the compatibility review to describe the adopted functional minimum and distinguish future build settings from the old archived package.

**Verification:** add a real-link regression in `tests/test_debian_package.py` that compiles a small C probe against all five installed runtime SONAMEs and runs the actual dependency generator. Use explicit SONAME linker arguments so the check needs runtime libraries rather than development-package symlinks; the initial generic `-l` form exposed missing host dev links and was corrected without installing anything. All 13 packaging tests and all **79** repository Python tool tests pass, with no skips. A separate actual frozen-worker dependency comparison records exactly five version-floor changes from 7.1.5 to 7.1.1 and identical other ELF dependencies. Debian's own version comparator accepts the tested `7:7.1.1-1ubuntu1.3` and current `7:7.1.5-0+deb13u1`, while rejecting 7.1.0. Keep `dependencies.json`, generated `shlibs.local` and tool-test logs under ignored `work/qa-ffmpeg711-adoption-20261125/`. The previously completed actual-library runtime tests remain the media evidence; no runtime code changed, so they are not repeated for this dependency-metadata promotion.

**Archive and scope:** the existing official `.deb` still has SHA-256 `c43a08adbbf690544984982ed52bf0eedb2bfa341a97e47f563d4339677e1370` and its old dependency metadata. The new minimum applies to the next full-package build through the maintained release workflow. No full application rebuild, release promotion, publication, VM install, workstation install or other dependency change is performed. The repository has no HEAD revision yet; use file/receipt hashes rather than an invented commit identifier. The initial public-source scan encountered an unrelated concurrently added vendor archive; a subsequent scan passes with **709 files, 247 Markdown links and no errors**, without changing that concurrent work. `git diff --check` and explicit whitespace checks for the changed files pass. Save the successful source-check JSON and file hashes with the adoption receipts.

## 2026-11-25 18:24 — Test a private FFmpeg 7.1.1 dependency trial; retain the official floor

Time zone: Africa/Tunis (24-hour time).

**Authorization and scope:** the user says to proceed with the FFmpeg-only experiment: lower the dependency in a private candidate, run real older libraries in isolation, and adopt the new minimum only if functionality and safety warrant it. Keep every other dependency, application code, local installation and official release artifact intact. No application compilation or host package change is needed for this test.

**Trial and isolation:** retain the official `winix-explorer_0.1.0_amd64.deb` hash `c43a08adbbf690544984982ed52bf0eedb2bfa341a97e47f563d4339677e1370`; extract and privately repack it as `0.1.0+ffmpeg711trial1`, changing only the five `libavcodec61`, `libavformat61`, `libavutil59`, `libswscale8` and `libswresample5` bounds from `>= 7:7.1.5` to `>= 7:7.1.1` and the trial version. Archive manifest checks confirm identical payload bytes, permissions, owners and links, and unchanged other control fields. The private trial hash is `42483084369e33fe7b32e519f035d478bcda181f75dbf8018a104ccffb844e9e`. Download the five actual Ubuntu security libraries at `7:7.1.1-1ubuntu1.3` with index SHA-256 verification and extract them under ignored `work/qa-ffmpeg711-20261125/`. A QA-only PATH wrapper inserts five read-only mounts into the unchanged worker sandbox, retaining its resource scope and restrictions; bind-now linking and a namespace version/hash probe establish actual use of the older libraries. No host library is replaced. The baseline uses the host's `7:7.1.5-0+deb13u1` with otherwise matching isolated profiles and binaries.

**Observed checks:** all 42 used FFmpeg functions exist in 7.1.1; 20 relevant normalized public headers match 7.1.5, and all 41 versioned worker FFmpeg imports resolve in the older libraries. Both versions pass the unchanged 38-test integration suite and three selected widget behavior tests for preview mode/settings, playback controls and independent stream positions. Additional IPC tests cover eight video/audio container combinations, six audio formats and three malformed/external-reference inputs. Both versions complete 16/17 matrix cases, with identical decoded PCM/RGBA payload hashes and the same pre-existing MPEG-2/MP2 audio error after seeking to 500 ms. Do not count that case as a complete pass or fix it in this scope. The short WAV falls back to hex and the HLS manifest to text; the latter does not exercise FFmpeg network rejection. Tests are offscreen and do not claim human listening/visual review or exhaustive exploit testing.

**Security decision:** verify the exact Ubuntu source packaging tar against its `.dsc`, apply all four distro patches to the affected upstream files in QA, and confirm the JPEG2000 channel-definition fix for CVE-2025-9951 is absent. Official Ubuntu tracking records the old release as end of life with that fix needed; upstream fixes it in 7.1.2 and Debian marks the 7.1.5 baseline fixed. The native decoder is selected in the candidate and successfully processes the benign JPEG2000/MOV fixture. This supports a relevant missing-patch finding, not a claim of sandbox escape. Functional compatibility is established for tested inputs, but the candidate does not satisfy the requested safety condition, so `binary_dependencies()` and the official dependency floor remain unchanged. A security-maintained 7.1.1-based distro revision would need separate patch verification and testing before adoption.

**Maintained files and reproduction:** add [the complete review](ffmpeg-7.1.1-compatibility-review.md) and update the deferred distro note with the FFmpeg result. Exact package/source checksums, frozen inputs, scripts, settings, mount logs, 38-test and widget logs, per-fixture JSON and the comparison are under `work/qa-ffmpeg711-20261125/`; use its `run.py`, `media-matrix.py` and `verify.py` as documented in the review. `summary.json` explicitly records `official_minimum_changed: false`, `host_packages_changed: false` and the failed security condition. No Git revision exists yet in this initial working repository, so receipts use file/archive hashes. `python3 -B tools/check-public-source.py` passes with 702 files, 245 Markdown links and no errors; `git diff --check` and explicit whitespace checks for the maintained documents pass. Re-running the evidence verifier passes, and the production dependency generator still matches its pre-experiment snapshot hash. No official release, target-VM install, publication or unrelated dependency work occurs.

## 2026-11-25 18:11 — Install and open the tested public-Qt-API build for local use

Time zone: Africa/Tunis (24-hour time).

**Authorization and scope:** after confirming that the installed/running local Explorer still imported Qt's private startup-ID function, the user explicitly requests using the new build for personal testing. Apply the already verified source fix locally without preparing another application package or changing the 0.1.0 version. The existing launcher resolves to `~/.local/libexec/winixexplorer`; preserve its development profile, plugin selection and desktop integration settings.

**Preparation and installation:** retain checksum-verified backups and a three-file installation plan under `work/qa-qt-public-api-local-install-20261125/`. The previous observed Explorer PID has already exited when the apply step refreshes process state; no old instance remains to close. Confirm Copy reports zero jobs. Atomically replace only `~/.local/libexec/winixexplorer`, `~/.local/libexec/winixexplorer-filechooser` and `~/.local/lib/winixexplorer/libwinixexplorerprivate.so.25.04.3` with their tested installed-form stage files. Keep the VCS library and addons in place. Verify each installed digest against the stage, each backup against its original digest, all three files' shared-library resolution and absence of direct Qt private imports. Provide the hash-checked `install-local.py --rollback` path for these three files; it preserves profile/preferences and refuses unrelated later binary changes.

**Observed running result:** launch through the user's existing `~/.local/bin/winixexplorer` wrapper, without `--new-window`, to use the normal saved session. Wait for both the native Wayland window and its D-Bus registration; an initial probe ran before service registration and is superseded by the successful readiness-aware verification. The visible process PID **324486** maps the exact newly installed executable (SHA-256 `a94ad01e993c10996b483cf30ee6555ebefa6d9095645a8dc34101e33e89d118`), the installed private library without a deleted/old mapping, native Qt Wayland and all five installed addons: This PC, Ribbon, Explorer Experience, Context Menu and Winix Preview. Request activation through its existing window D-Bus method and confirm it remains running at that verification point. The window is subsequently no longer running; no new coredump is found, and the normal launcher continues selecting the updated binary on its next use. The default-manager association, global shortcuts, launcher, desktop entry and chooser service retain their recorded pre-install hashes.

**Chooser provider refresh:** subsequent D-Bus inspection finds an older idle provider still mapped to a deleted executable/library inode from earlier local updates. Verify that its exported object tree contains no active `/request/` objects, terminate only that idle owner (PID 78912) and reactivate the same unchanged service through D-Bus. The new provider PID **325405** matches the newly installed executable hash and maps the current private library without a deleted mapping. The portal broker and Copy process are not restarted. Record this supplemental check in `provider-refresh.json`.

**Receipts and limits:** `installation-plan.json`, `installation.json`, `running-verification.json`, original binaries/profile snapshots and launch/ldd logs are retained in the local QA directory. All **11** official/shared package-bundle files retain their previous digests; no application package, public source archive or release version is replaced. This local installation uses the system's existing Qt; the separately isolated Qt 6.10.2 runtime was only a source-fix compatibility test. The prior source validation remains its dated pre-install record. No new code change, public upload or commit is made; this turn verifies local installation/startup rather than claiming the user's manual functional testing is complete.

## 2026-11-25 17:58 — Remove the exact Qt private ABI dependency and verify newer Qt startup

Time zone: Africa/Tunis (24-hour time).

**Reason and scope:** the user authorizes fixing and testing the source's exact Qt restriction, without building another 0.1.0 package or preparing 0.1.1. Keep the canonical AppStream version/date unchanged. No official application package is rebuilt, promoted or installed; no desktop defaults are changed and no commit is created. Verify all 11 recorded official/shared bundle files against their pre-task SHA-256 values.

**Startup and packaging changes:** update the effective host `src/main.cpp` to retain `DESKTOP_STARTUP_ID` before QApplication consumes/unsets it, then forward that value through the existing X11/D-Bus activation path. Remove the private Qt header, the `Qt6GuiPrivate` lookup and the `Qt::GuiPrivate` link. Preserve Wayland token handling and the receiving window's KDE activation calls. Remove the explicit private-ABI pin from both Debian builders and the explicit `qt6-base-private-dev` build dependency. Preserve ordinary minimum-version calculation from every ELF through `dpkg-shlibdeps`; reject any unexpected generated private Qt requirement. Extend `tools/debian_package.py` to reject direct Qt private symbol references in runtime payloads and Qt copy relocations in the host/chooser. Update the build/package/test guides and clarify that the archived Ubuntu/Mint/Zorin evidence still refers to the unchanged older package.

**Additional portability finding:** the first complete Qt 6.10.2 runtime experiment reaches QApplication initialization but crashes with the original executable's ELF copy relocations. A controlled `-fPIC` rebuild removes those relocations and passes the same startup tests. Make this automatic for Linux GCC/Clang in the host CMake project, including its static code and chooser executable. Restore the initially empty `CMAKE_CXX_FLAGS` cache value and rebuild from these maintained source options; the final verification therefore requires no local flag override. Regenerate `changes/patches/winixexplorer-host.patch.xz` and verify a fresh reconstruction matches all **977/977** effective files. Keep the new readable startup regression in `changes/additions/src/tests/startupactivationtest.cpp` and add it to the required host policy (28 total configured release suites); update the policy regression accordingly.

**Observed verification:** all **78 Python tool tests** pass, including minimum Qt dependency preservation, rejection of private imports/generated pins and host/chooser Qt copy relocations. The final rebuilt executable passes six serial platform/version runs: offscreen, X11/XWayland (`xcb`) and native Wayland, on both Qt **6.8.2** and **6.10.2**, with **7 passed, 0 failed, 0 skipped** in each run (including setup/cleanup). The regression launches the real executable and uses a synthetic existing-window D-Bus service to check absent, X11, Wayland and competing tokens, folder forwarding and explicit new-window startup. The focused audit runner also passes startup activation and all **8** default-setting cases. The chooser checks pass **15** cases with one explicitly recorded `sharedMainWindowUi` skip because addon roots were not selected, plus **4** settings cases. The chooser's initially missing settings-test target is built before the successful final run. Preview and inspect CLI help also run with Qt 6.10.2; sandboxed Preview rendering is not rerun.

**Runtime/dependency evidence:** stage the rebuilt host/chooser with DESTDIR, then place only those two installed-form executables into an extracted, unchanged-remaining-payload QA fixture; do not call a package builder. All **20** ELF files pass payload validation, with zero direct Qt private imports and zero Qt copy relocations in the two rebuilt executables. The real dependency generator runs against that fixture inside a read-only disposable Debian build filesystem and produces ordinary requirements including `libqt6core6t64 (>= 6.8.2)`, without `qt6-base-private-abi`. The new guards reject the original archived private-ABI executable and the intermediate public-API executable with Qt copy relocations. The official archive, matching source, receipts/checksums and shared copy remain unchanged.

**Reproduction and limits:** build `startupactivationtest`, `defaultsettingstest`, `winixexplorer-filechooser`, `winixchoosertest` and `winixchoosersettingstest` with ordinary CMake commands; run the focused audit filter `^(startupactivationtest|defaultsettingstest)$`, the chooser runner with `--unit-only`, and the native startup commands in `docs/testing.md`. For the newer-runtime runs, set process-local `LD_LIBRARY_PATH`, `QT_PLUGIN_PATH` and `QT_QPA_PLATFORM_PLUGIN_PATH` to a complete Qt 6.10.2 installation. Locally verified Qt-for-Python wheel hashes and the matching official Qt Core5Compat archive receipt are retained under `work/qa-qt-public-api-20261125/`; no system Qt installation is replaced. Early incomplete-module attempts and an invalid Wayland rerun overlapping a diagnostic relink are retained as failed diagnostics; all final runtime runs occur after builds complete. This is targeted source validation, not a release certificate, full Preview/device/network regression or Fedora package compatibility claim. Public-source and shell/whitespace checks complete with the final log update. The machine-readable local evidence is `work/qa-qt-public-api-20261125/results.json`.

## 2026-11-25 16:54 — Record the Zorin OS installation failure

Time zone: Africa/Tunis (24-hour time).

**Reason and findings:** the user requests reading the Zorin OS error directly and recording it for later. Inspect the active guest's terminal and attached optical-media metadata. The displayed Qt candidate is `6.4.2+dfsg-21.1build5`, below the required 6.8.2, with unavailable KDE Frameworks 6, FFmpeg and Qt private ABI dependencies and the listed Bubblewrap/systemd requirements. This closely matches the previously observed Mint failure. The attached ISO is named `Zorin-OS-18.1-Core-64-bit.iso`; the running release is not inferred from that filename.

**Documentation and checks:** extend [the existing compatibility note](ubuntu-mint-compatibility.md), preserving its path and earlier findings, with the exact visible dependency lines, final APT message and remaining checks. Check the transcription against the terminal capture, read back the changed sections, verify relative documentation links and run the scoped Git whitespace check. Keep the capture outside the repository and append the requested follow-up pointer under the memory extensions. Work remains deferred; no guest command, application code, dependency declaration, installed package or release artifact is changed. No commit is created.

## 2026-11-25 16:42 — Record deferred Ubuntu and Linux Mint compatibility failures

Time zone: Africa/Tunis (24-hour time).

**Reason and scope:** the user requests a side note so the Ubuntu and Mint installation failures can be revisited later. Add [the compatibility note](ubuntu-mint-compatibility.md) with the directly observed dependency errors, the confirmed Ubuntu 26.04.1 release correction, the Mint Qt 6.4.2 candidate and missing dependencies, the distinction between a private Qt ABI and an FFmpeg library major version, and the remaining target-specific checks. Identify the attempted legacy package name separately from the current public name. Mint's running release remains unconfirmed; its attached ISO filename is not treated as proof of the guest release.

**Checks and results:** review the note against the guest terminal observations, the inspected ELF dependencies and the maintained dependency generator; read back the new file, check its relative documentation links and run the scoped Git whitespace check. Compatibility work remains deferred. This documentation change does not modify application code, dependency declarations, VM settings, installed packages or release artifacts. No runtime test, rebuild or successful installation on either target is claimed. No commit is created.

## 2026-11-25 16:32 — Verify and adopt the final winix-explorer 0.0.10 package

Time zone: Africa/Tunis (24-hour time).

**Release validation:** the single unified desktop workflow passes all 74 Python tool tests, 27 selected CTest suites, installed author/license/all-five-addon startup checks, 16/4/12 chooser unit/settings/native results, native Wayland startup and all 38 packaged Preview sandbox integrations. Exactly seven named direct-suite skips remain the approved persistence-helper/filesystem-capability cases. The new required `rename-upgrade` check passes: APT replaces the legacy fixture, removes its old-only marker, installs the exact complete payload and runs `winix-explorer --version`. Reinstall/remove/purge preserve two synthetic preferences and 149 stock Dolphin-data files and leave zero package files.

**Actual predecessor check:** after the workflow purges its test package, use the same managed runtime filesystem and Capsule to install the actual previous official `winixexplorer` archive (SHA-256 `97d31851453a36722450833bf5959315f600740780b286b66cae31b2e9ede6d5`), install the exact new archive through APT, verify old-package removal, every new payload digest and removal of the old documentation directory, and rerun the installed public-command/desktop/author/license/addon checks. Remove and purge `winix-explorer` and confirm the baseline and zero package files. This supplemental check uses no workstation package operations; its private receipt is `work/qa-package-rename-final-20261125/real-transition.json`. Delete the temporary copied predecessor after successful verification.

**Authorized promotion:** replace the complete official bundle and shared archive with `winix-explorer_0.1.0_amd64.deb`, 5686276 bytes, SHA-256 `c43a08adbbf690544984982ed52bf0eedb2bfa341a97e47f563d4339677e1370`. Matching source SHA-256: `fd8bb6607a802e996be13fb46b0d70815058dbd8600bf75698b2fe6db7df042c`. Verify the full bundle before/after replacement and the shared copy against the master. Remove the old-named official/shared Debian archives and obsolete matching sidecars. Keep source, inputs, environment versions, receipts, report, manifest and checksums together. Record the corrected artifact and transition evidence in the maintained validation record, and append the approved public package/command correction to memory. No application settings migration, workstation installation, public upload or commit is performed. Existing Discover-local-file and optional-platform/device/browser coverage limits remain as documented.

## 2026-11-25 16:21 — Retain nested Qt-generated sources in imported build caches

Time zone: Africa/Tunis (24-hour time).

**Observed failure and cause:** the imported build reaches Explorer Experience and stops because `runtime-test.moc` is missing. The cache-copy scratch exclusion used a recursive `runtime-*` glob, unintentionally excluding required nested generated sources as well as top-level package staging directories. Restrict the exclusion to the top level of the build tree. Extend the independent-cache regression to require a nested `runtime-test.moc` while still omitting a top-level scratch directory. All 74 Python tests pass.

**Recovery:** retain the successful compatible environment/toolchain and ordinary incremental outputs. Restore only missing files from the unchanged parent build cache (preserving existing new outputs and timestamps), then use the documented explicit source refresh to freeze the corrected cache implementation and rerun build/runtime/test approval. No candidate is promoted after the failed build, and the prior verified parent bundle/current official package remain unchanged. This is a build-cache copy correction, not a product-code or user-setting change.

## 2026-11-25 16:16 — Preserve compatible imported-cache provenance during source refresh

Time zone: Africa/Tunis (24-hour time).

**Correction before final approval:** a new imported-cache run must keep its completed cache-provenance checkpoint when `--resume --refresh-source` follows a source correction; otherwise it tries to copy into its already populated build directories. Retain that checkpoint only when environment/recipe compatibility and successful cache status remain valid. If recipes differ, drop the cache origin and marker and follow the normal refreshed-run path. Add a regression exercising both compatible retention and incompatible invalidation, always discarding runtime/build/test approval. The tool suite now passes 74 tests.

**Execution:** the independent cached run successfully clones the prior build, refreshes dependencies and completes runtime provisioning/reconstruction/Rust/tool tests. Interrupt only its managed process group during its build stage, before any bundle approval, to refresh the tooling source and exercise the corrected supported resume path. Retain base, imported-cache provenance, compatible build environment and pinned Rust; recreate the runtime environment and rerun source/build/all checks. The parent verified bundle/cache and official current artifact remain unchanged. The completed actual-predecessor check remains required before promotion of the corrected documentation layout.

## 2026-11-25 16:11 — Complete icon-license relocation and support independent cached rebuilds

Time zone: Africa/Tunis (24-hour time).

**Finding before official promotion:** the first renamed candidate passes the full 71-test/27-suite/38-Preview workflow and the synthetic APT rename gate. The supplemental actual-archive upgrade confirms old-package removal and complete new payload hashes, but the old documentation-directory assertion stops approval: the new package itself still owns ten icon-license files under the old doc directory. The attribution file had moved while the adjacent CMake `install(DIRECTORY .../licenses)` destination had not, leaving its relative license references split. Move that remaining destination to `share/doc/winix-explorer/icons`. Do not modify the existing verified candidate or its source archive; it is not promoted as the final official artifact. Cleanup removes the disposable package after the failed supplemental assertion, preserving diagnostic logs.

**Unified rebuild cache:** add explicit `--build-cache-from` to create a new run by independently copying only a compatible build filesystem, CMake build material and reconstructed host. Require the previous successful build, identical base SHA and unchanged environment/dependency/Rust recipes and marker. Do not copy test/approval/runtime state or share writable files/hardlinks. Re-provision build dependencies, reconstruct current source and use the existing content/mtime synchronization for incremental CMake builds; always recreate the minimum runtime root and rerun all required checks. Record the cache origin privately and its recipe/base provenance in reports. Existing approved bundles and parent cache remain unchanged. Unit regressions cover independent copies, preserved unchanged-source timestamps, omitted approval/runtime state and rejection of differing recipes/base. Document the optional flag in the maintained workflow guide; cold builds remain supported by the default command.

**Verification:** 73 Python tool tests pass. Regenerate the host patch and freeze a new source snapshot for a separate cached desktop workflow, then repeat the actual previous-package transition before promotion. The previous actual package remains available privately for that test. Final corrected artifact hashes and results will be appended after successful checks. No workstation installation or online publication occurs.

## 2026-11-25 15:41 — Adopt the public winix-explorer package and launch command

Time zone: Africa/Tunis (24-hour time).

**Authorization and scope:** the founder requests `winix-explorer` for launching and APT removal, consistently with `winix-copy` and `winix-desktop`, and authorizes rebuilding/replacing the current archive if necessary. Rename the actual Debian Package field and artifact, not only the external filename. Keep version 0.1.0, first official date 2026-11-25, JokanderX authorship, GPL-3.0-or-later and the permanent product description. Update README, package/build/workflow guidance and approved project decisions. Internal settings, D-Bus, plugin, library and executable identities retain existing integrations; the public installed/development command is a relative `winix-explorer` link to the existing executable, and the desktop entry uses the new command.

**Implementation:** canonical AppStream owns the new Debian package name and validates its syntax. Full and host-development builders use it for Package/Source fields, artifacts and private-library dependency ownership; installed license documents use `/usr/share/doc/winix-explorer`. Declare `Conflicts: winixexplorer` and `Replaces: winixexplorer` so APT takes over the retired package and shared paths without force-overwrite. Host CMake creates the public link after linking the executable and installs it alongside the compatible internal command. Runtime payload checks require the contained relative link. Archive checks compare Package and rename relationships with metadata. Installed checks query the new package, verify the desktop/public command and launch through it; native Wayland checks also launch the public command. CI removes/purges the new package name.

**Required transition check:** after fresh install/startup/chooser/Wayland/Preview, reinstall and removal, the unified workflow installs a minimal old-name package fixture sharing the binary and desktop paths plus a legacy-only marker. It installs the exact new archive through APT, checks old-package removal and marker cleanup, verifies every installed payload hash and the public command, then purges the new package. Preferences and stock Dolphin files are checked throughout. The legacy fixture is private test evidence and is excluded from the candidate bundle. This check is required for approval and recorded in the report.

**Checks before freezing:** all 71 Python tests pass, including public-command target rejection, invalid metadata and the old-name fixture contents. A minimal build/install using the exact CMake link commands confirms that the installed alias remains a relative symlink and executes correctly. The development shell recipe passes `sh -n`. Synchronize canonical additions and regenerate the reconstructible host patch, then run the single unified desktop release entry point. Final package/checksum/transition evidence will accompany the approved bundle and be recorded after completion. No workstation install or online upload is part of this task.

## 2026-11-25 15:04 — Approve and replace the final metadata-corrected 0.0.10 bundle

Time zone: Africa/Tunis (24-hour time).

**Verified outcome:** the unified desktop workflow completes successfully from its immutable 699-file source snapshot. All 69 Python tool tests and 27/27 required CTest suites pass. Exactly seven named direct-suite skips remain within the existing allowlist: six persistence subprocess helpers and one filesystem-capability case. Archive inspection verifies the canonical JokanderX/GPL-3.0-or-later product identity and the identical English AppStream/Debian descriptions. The installed executable reports the founder and GPL version 3 and retains Dolphin authors; all five packaged addons load. Chooser unit/settings/native results pass 16/4/12 with no failures or skips; native Wayland startup and all 38 packaged Preview sandbox tests pass. Reinstall/remove/purge preserve two synthetic preferences and 149 stock Dolphin files, with no package files remaining.

**Authorized final artifact:** replace the preliminary official bundle and shared Debian archive with the verified metadata-corrected 0.1.0. The official package is `work/packages/debian13-amd64/winixexplorer_0.1.0_amd64.deb`, 5685004 bytes, SHA-256 `97d31851453a36722450833bf5959315f600740780b286b66cae31b2e9ede6d5`. The matching source SHA-256 is `dfe3294e59841fc8969d1f048cfca2d6296c3964b2713e99563aaa9355118265`. Copy the complete approved source/input/environment/receipt/report/manifest/checksum bundle together, verify every checksum before and after promotion, and verify the shared archive against the master. Remove the superseded official artifact files after successful replacement. Keep private workflow evidence under ignored `work/qa-final-metadata-20261125/`; update the maintained release validation record to the final values, and append the requested superseding memory note. Generated post-build evidence lives beside the immutable source snapshot. No workstation installation, public upload or repository commit occurs.

**Limits:** Discover's generic local-file header still supplies an empty author/unknown license, as documented from its owning source; correct package metadata does not claim to alter that installer. AppStream's missing-public-homepage warning remains. Hosted CI, first-time mmdebstrap bootstrap and the optional storage/network/browser/other-platform scenarios listed in the report are not executed. The rootfs-cache build and full desktop release profile are exercised.

## 2026-11-25 14:42 — Finalize product authorship, GPLv3 metadata and permanent description

Time zone: Africa/Tunis (24-hour time).

**Authorization and durable decisions:** the founder explicitly requests persistence of the approved release/build decisions, author JokanderX, an appropriate GPL version 3 license, a useful permanent Dolphin-based product description, and rebuilding the final authoritative 0.1.0. Add `docs/project-decisions.md`, link it from AGENTS.md and README, and append a superseding note to the requested external memory extensions. Keep the first official date 2026-11-25 and independent opt-in integration. Do not install on the workstation or publish online as part of this rebuild.

**Metadata and license:** canonical AppStream declares developer JokanderX, GPL-3.0-or-later, an explicit Debian package mapping and a product summary/three user-facing paragraphs. The combined application selects the later-version permission in GPL-2.0-or-later code; preserve original SPDX and KDE/third-party credits, alternative GPLv3 options and compatible LGPL/BSD/MIT notices. The installed copyright record and licensing map explain the distribution terms rather than replacing individual file licenses. The host About dialog identifies JokanderX first, retains Dolphin's author list, reports GPLv3-or-later and stops presenting Dolphin's homepage/bug destination as Winix's own. README uses the same product identity and no unrelated companion-app description.

**One metadata source and release gates:** `release_config.product_metadata` validates the canonical product fields and reads permanent description paragraphs. `debian_description` applies Debian continuation/paragraph formatting. Both builders share validated maintainer defaults derived from the canonical developer; an explicit packaging contact remains overridable and the existing localhost default is documented as a local placeholder. The package receipt records product/maintainer data. Archive inspection rejects a differing packaged author/license/description, receipt or Debian description. `check-debian-install.py` checks the exact installed executable's `--author` and `--license`, including retained Dolphin attribution. Add negative metadata/control-injection regressions and a wrapping/default-maintainer check.

**Actual installer behavior:** inspect the exact upstream Discover v6.3.6 and PackageKit v1.3.1 owning source, matching the installed versions. `PackageKitResource::author()` returns an empty string, `LocalFilePKResource::name()` uses `QFileInfo::baseName()`, and `AptJob::emitPackageDetail()` hardcodes the license to `unknown`. This path does not extract embedded AppStream. A `.deb` metadata change cannot correct those generic local-installer header fields; document that limitation with exact upstream links instead of adding ignored custom fields or changing host Discover. The new Debian long description is consumed by that same path. Installed AppStream and the application's own About view carry the correct identity.

**Checks before freezing:** 69/69 Python tool tests pass. `appstreamcli validate --no-net` finds no metadata errors, with the documented missing-public-homepage warning; do not invent a project homepage. Synchronize canonical packaging additions and regenerate the reconstructible host patch. The unified desktop workflow will produce the exact rebuilt archive, full test/lifecycle evidence and matching source; its report accompanies the approved bundle. Final promotion/checksum evidence is recorded after that run. No repository commit is created.

# Public development log

## 2026-11-25 13:28 — Unify release identity, isolated builds, validation and checkpointed bundle approval

Time zone: Africa/Tunis (24-hour time).

**Reason and authorization:** the user requested a unified future release process after discussing the manual steps and environment failures in the 0.1.0 preparation. Add one supported local entry point while reusing the existing package builder, source exporter, reconstruction, Rust bootstrap, audit runner and installed checker. Keep the current official package/source/checksums as immutable existing artifacts; exercise the new workflow in a separate experimental output directory.

**Identity and packaging:** the first canonical AppStream release entry now supplies version/date to Python via `tools/release_config.py` and to the reconstructed host via canonical `packaging/debian/release.cmake`. Replace the host's duplicated hardcoded version with that include and regenerate the reconstructible host patch. `build-debian-package.py` defaults to this identity, rejects a conflicting `--version` and records the release date. The pinned KDE source/library versions retain their own values. Add the missing alternate file-manager desktop registration directly to `defaultsettingstest.cpp`, making its external-change test independent of installed Nautilus.

**Workflow and shared checks:** `tools/release.py`, `release_environment.py`, `release_checks.py`, `release-checks.py` and `release-policy.json` coordinate frozen checked source, verified base extraction/cache, separate Debian dependency/runtime filesystems, pinned source/toolchain setup, package build, archive inspection, the required 27-suite matrix, installed library/addon checks, GTK/Qt/provider checks, native Wayland and real-session Preview integration, and install/reinstall/remove/purge with fixture/stock-file preservation. Package commands run only through managed Bubblewrap filesystems and fakeroot; package service startup is disabled. The source mounts are read-only, and digests are checked before approval. The default desktop profile requires session checks; CI records them as skipped and keeps `ready_for_release` false. Network/device/browser/other-platform gaps remain explicit. CI uses the same identity, archive inspector and fixed suite policy in its existing disposable container.

**Checkpoint and output behavior:** every stage writes state/progress/failure reports. Resume requires identical source/identity/profile and verifies recorded outputs before reuse; package installation state is reconciled for runtime checks. Required failures, unlisted case skips and missing suites block the final bundle. Output directories cannot replace existing bundles. Completed bundles and interrupted final-copy intents have checksum-based verification. Save package/receipt, matching source, source input manifest, Cargo lock, dependency versions, report, manifest and SHA-256 sums together after validation. See [the workflow guide](release-workflow.md) for one-time prerequisites, verified-base import, desktop/CI profiles, resume commands and coverage limits.

**Clean-environment findings and corrections:** the first automatic run correctly stops before approval when `detailsheadertest` compares a crop containing both the branch primitive and part of the theme-dependent folder icon. A private isolated probe confirms that using a transparent synthetic item pixmap makes all 16 branch-hover rows pass without changing the product renderer or expected branch image. Canonical `detailsheadertest.cpp` now contains that independent fixture. A minimum runtime install also exposes the filename-search worker's soft dependency: the installed chooser's search case passes after installing `kio-extras`. Promote that existing recommendation to an explicit package dependency and require it in archive inspection. Both findings remain in the failed attempt's private logs; no failed bundle is approved.

**Refresh, metadata and skip policy:** add explicit `--resume --refresh-source` for source fixes after a failed run. Archive the prior reports/logs, invalidate all source/build/check approval and recreate the runtime environment; retain a compatible build environment/toolchain and CMake cache, preserving modification times only for byte-identical reconstructed files. Keep approved output bundles immutable. Forward and checkpoint standard maintainer metadata. Record named allowed case skips and their reasons, and reject other Qt/Python skips or empty required Python runs. The named persistence subprocess helpers are not optional Copy-backend tests; the suite also has a filesystem-capability case. Add binutils/readelf to host prerequisites and print work/output paths before starting. The chooser runner also creates its synthetic applications menu in ordinary and QtTest configuration locations, removing another assumption about the installed desktop.

**Final verification completed 2026-11-25 14:24:** the complete refreshed desktop workflow passes from its checked source snapshot, including **66 Python tool tests**, **27/27 selected CTest suites**, installed startup/all five addons, **16 chooser unit + 4 settings + 12 GTK/Qt/provider results**, native Wayland startup and **38/38 packaged Preview sandbox integrations**. Exactly seven named direct-suite skips are recorded: six persistence subprocess helpers and one filesystem-capability case. Install/reinstall/remove/purge preserve **two synthetic preference files and 149 stock Dolphin-data files**, with zero package files remaining. The experimental bundle's full `SHA256SUMS` verifies. A subsequent unchanged-source `--resume` verifies the complete bundle without rebuilding or reinstalling. The first failed attempt is retained in `history/`; the source-refresh path is exercised, including compatible environment/toolchain reuse and incremental reconstruction/build. The original official package, source archive, checksum list and shared copy retain their initial hashes.

**Final guard and limits:** after the successful full scenario, add a unit-tested rejection of a different base checksum on resume, and use mmdebstrap's documented `--skip=output/dev` so its output is suitable for safe extraction/private device setup. The final Python tool suite passes **67/67**. No compiled application source changes after the end-to-end scenario. [The sanitized workflow validation](validation/2026-11-25-release-workflow.json) records exact evidence and limits. The verified-base import/cache path is exercised; first-time mmdebstrap bootstrap and hosted CI are not executed here. Network/device/browser/other-platform coverage retains the policy's explicit gaps. No new public release, workstation package installation or commit is performed. Private evidence remains under ignored `work/qa-release-workflow-20261125/`.


## 2026-11-25 12:43 — Establish the first official Winix Explorer 0.0.10 release

Time zone: Africa/Tunis (24-hour time).

**Authorization and identity:** the user designated 2026-11-25 as the start of the official release series and requested complete removal of previous release artifacts and announcements. Set the changelog, README, packaging guide and canonical AppStream entry to the first official stable 0.1.0 release dated 2026-11-25. Retain the independent application version and pinned Dolphin base. Remove obsolete release validation records, announcements and dedicated release artifact trees, including the two obsolete Debian archives in the local VM share. Preserve unrelated implementation history and current development installations/preferences. Reuse only the disposable dependency filesystems for fresh build/runtime checks.

**Packaging correction:** the clean dependency filesystem exposes missing SVG icon support: `thispcbreadcrumbsettingstest` fails its suite-icon assertion and four appearance rows in `experiencesettingstest` have null pixmaps. Debian 13 separates the icon/image engines into `qt6-svg-plugins`; linking the SVG library is insufficient. Add that package explicitly to `tools/build-debian-package.py` runtime dependencies and `tools/debian-build-dependencies.txt`, document the requirement, synchronize the frozen source inputs and rebuild. Both affected suites pass with the plugin. The final runtime install automatically resolves this dependency. The initial archive is deleted and only the corrected archive is designated official.

**Final verification completed 2026-11-25 13:02:** all seven projects build from the checked source export. Fresh host reconstruction matches **975/975 files** and the final **636 frozen build inputs** match current source. Python tool checks pass **37/37**. The selected CTest matrix passes **27/27 suites** (14 host, 10 component, 3 Preview); named persistence helper cases and a filesystem-capability case are skipped during the direct suite invocation. The alternate-manager suite first lacked its assumed Nautilus desktop registration; adding a synthetic alternate-manager fixture in the disposable filesystem makes the unchanged suite pass. Inspect **504 runtime file digests**, **20 amd64 ELF files**, root ownership, modes, symlinks, MD5 sums and **85 Cargo crate notices**. No workstation paths are found. The final extracted package passes **38/38 Preview integrations** through the real systemd/Bubblewrap sandbox. Installed chooser checks pass **16 unit, 4 settings and 12 GTK/Qt/provider results**, without failures/skips. The installed package resolves all shared libraries and loads all five addons offscreen and on native Wayland.

**Install/removal and artifact:** install, reinstall, remove and purge the corrected archive in a disposable Debian runtime filesystem; preserve both synthetic preference files and all **149 stock Dolphin-data files**, with zero package files remaining after removal/purge. Run removal and purge separately from an installed state because APT cannot locate a fully removed local-only package. The official artifact is `work/packages/debian13-amd64/winixexplorer_0.1.0_amd64.deb`, **5,680,280 bytes**, SHA-256 `6815ea56addb80bcc900944111690b91373556331ad53f8f5e2cd125a034c59d`. Prepare matching checked source, build-input manifest, Cargo lock, release manifest and SHA-256 checksums. Update the retained README snapshot's release paragraph along with current public documentation.

**Scope and reproducibility:** exact current results, commands and limits are in [release validation](validation/2026-11-25-release-0.1.0.json). Private build/test logs stay under ignored `work/qa-release-0.1.0-20261125/`. Native checks cover startup/addon mapping and the recorded chooser fixtures; full host/Ribbon suites, interactive file operations, live network fixtures, privileged devices and other platforms remain unverified. AppStream retains the missing-homepage warning and the package uses the placeholder maintainer contact. No workstation installation, remote publication or commit is performed.

## 2026-11-25 11:44 — Document desktop defaults and the shared Explorer file chooser across feature references

Time zone: Africa/Tunis (24-hour time).

**Request and coverage:** the chooser implementation and dated checks were already documented, but the short/full feature inventories and public overview did not explain the new workflow. Update `features.md` and `features.full.md` with default folder handling, independent Meta+E, browser upload/save-location selection, the existing shared Ribbon/search/Preview/Details window, selection controls, GTK/Qt routing and Virtual Machine Manager's local helper. Preserve the full inventory's working-review status and unrelated existing entries. Distinguish a default file manager from a file chooser and shortcut; keep all integrations opt-in, document reversal and preserve later user edits. Record local/mounted path scope, custom-picker exclusions, automatic-download prompting and unverified Qt 5/sandbox grants.

**Documentation and metadata:** add `docs/desktop-integration.md` as the user-facing guide to Configure → Winix → General, its Defaults/File dialogs groups, all four exact controls, activation and restoration. Explain that a manager launcher provides its process environment but does not refresh a cached broker. Extend README, CHANGELOG, identity/runtime notes, KDE patch scope, packaging, testing and release-preparation guidance. Clarify that dated source/local-install chooser checks do not certify a new complete Debian candidate. Update the canonical AppStream description to mention the same optional roles and complete component bundle; synchronize that XML to both effective source trees. Runtime code, preferences, services and installed binaries are not changed in this documentation task.

**Verification and observed limits:** the publication/source/link check passes, and all **37 Python tool/routing/publication tests** pass. AppStream XML parses. Compare before/after `appstreamcli validate --no-net`: both exit **3** with identical existing `url-homepage-missing` diagnostics; the description changes add no validator issues. A real project homepage remains release-preparation work rather than an invented URL. Runtime/native suites and the complete Debian build are not repeated for documentation/description changes; the existing dated records remain the evidence for those behaviors. Private before/after files, validation output and checks remain under local QA work. No commit revision exists for this work.

## 2026-11-25 11:42 — Put Winix last in Settings and use the supplied suite mark

Time zone: Africa/Tunis (24-hour time).

**Request and behavior:** place the Winix suite entry after every native settings entry, including optional User Feedback. Its tabs are General, optional Winix Preview, This PC, optional Experience, and Winix Copy. This PC has no tab icon; its customized name still updates live. Use the supplied suite SVG for the Winix sidebar entry at the native sidebar icon size, retaining proportions and applying normal, selected and disabled palette text colors. Refresh it when an open dialog changes palette so the dark mark stays visible in dark mode.

**Implementation and porting:** update the reconstructed host's `src/settings/winixexplorersettingsdialog.{cpp,h}`: delay suite-page insertion until the native entries are complete; create This PC after Preview; retain the appearance-name signal while removing the tab-icon update; add `updateWinixIcon()` and the palette-change handler. Bundle the exact supplied vector as canonical `changes/additions/assets/branding/winix-logo-main.svg`, with a shared resource alias in `assets/icons/icons.qrc`, and document it in the branding README. Update existing breadcrumb, Copy dialog and This PC appearance assertions for the new ordering and icon-free tab. Synchronize both effective source trees. No commit revision is available.

**Reproducible checks and observed results:** build `winixexplorer`, `winixexplorer-filechooser`, `thispcbreadcrumbsettingstest`, `thispcappearancetest`, `winixcopysettingspagetest` and `defaultsettingstest` with `cmake --build work/qa-filechooser-20261124/build-host --target ... --parallel 4`. Run `tools/run-audit-checks.py --component host --host-plugins all --build-root work/qa-filechooser-20261124 --filter '^(thispcbreadcrumbsettingstest|thispcappearancetest|winixcopysettingspagetest|defaultsettingstest)$'` with a private output directory: all four suites pass (14 breadcrumb, 7 appearance, 8 default-settings and 13 Copy results; 20 optional real-Copy-backend cases are skipped). Repeat the existing breadcrumb/Copy suites with `--host-plugins base`: both pass, exercising the absent-Preview/Experience layout. The appearance suite confirms renaming This PC still updates its tab while its icon remains empty. A private dialog probe requires the exact five-tab order and last sidebar position, validates the bundled SVG and opaque palette-colored icon pixels across a live System-light/Dark/System-light sequence, and captures both LTR and RTL at 100%, 125% and 200% scaling. Inspect the captures for native 32-pixel sidebar sizing, proportion, visibility and tab order. The first visual harness needed correction to use the actual appearance configuration and compare fully opaque pixels; its failed receipt is retained. Fresh reconstruction with `tools/reconstruct-host.py` matches all 975 effective files; the source checker and `git diff --check` pass.

**Installation and limits:** stage through CMake, then atomically install only the Explorer executable, chooser executable and private library into the existing user-local prefix. Preserve the three prior files and SHA-256 receipts. Installed hashes match the stage; both executables resolve their libraries. The private probe loaded against the installed private library passes the same layout/palette assertions, and the installed executable reports its version. Existing application/provider processes were left running and need reopening to load the new code. The configured build has User Feedback disabled, so that conditional entry is covered by insertion placement rather than a runtime test. Captures are offscreen checks, not a native interactive Plasma run. The Debian package is not rebuilt. Private source backups, logs, captures, reconstruction and installation receipts are under ignored `work/qa-winix-settings-order-20261125`.

## 2026-11-25 11:29 — Show Markdown as selectable formatted text

Time zone: Africa/Tunis (24-hour time).

**Reason and resulting behavior:** the previous themed Markdown preview was still a page raster, so words could not be selected and fitting a page to a narrow pane reduced the whole document. The default widget now displays actual read-only formatted text: headings, emphasis, strike-through, inline/fenced code, quotes, lists and tables, with native keyboard/mouse selection, copy, font zoom and width reflow. Markdown syntax stays in the optional Source view. Body text, links, code shading, table headers and borders follow the application palette without a white sheet. The validated document is cached across Source toggles, theme changes and zoom; selection, source block and scroll are retained. Image references display alternative text and link labels have no automatic activation.

**Implementation and porting:** add internal `winixpreview/src/markdownmodel.{h,cpp}` to the core and worker. Its versioned decoder checks exact fields/types and aggregate budgets before creating typed blocks/runs/tables. `src/worker/markdown.cpp` keeps Qt Markdown parsing, HTML/resource restrictions and source access in the sandbox, exports the bounded model, and advertises `formattedTextVersion: 1`. Inputs exceeding model limits return the existing worker text-backend metadata with `formattedFallbackReason`. Existing page/transparent-RGBA rendering remains available for the inspection CLI and older clients. `src/widgets/markdownview.{h,cpp}` constructs a read-only `QTextEdit` document using text cursors and fixed formatting choices; no file-derived HTML or Markdown is parsed in the host. Its display document denies resource loading. `src/widgets/previewwidget.cpp` routes one `markdown-document` reply to the new view, integrates Source/Reset/font zoom/cancellation, and hides the page counter through its toolbar action. Apply table-cell brushes after first-block character formats so header shading and borders survive; reset paragraph formatting before inserting tables and remove code-line gaps. `src/app/inspect.cpp` adds `--formatted` for the same validated model. Update CMake, README, architecture/protocol, formats, security, backend and validation guidance. There is no commit revision for this work.

**Bounds and trust:** the host accepts at most 8 MiB of model JSON, 2 MiB aggregate text, 16,384 blocks/visual lines, 65,536 runs, 32,768 UTF-16 characters per block, 4,096 table cells, 64 columns and eight indentation levels. It rejects unknown resource/font/property fields, nested tables, inconsistent or cross-cell list identifiers, unsupported styles and embedded paragraph/object controls. List styles are limited to disc/circle/square/decimal. HTML parsing, URL/resource loading and document parsing remain disabled in the host; bounded Qt text layout/painting runs there and remains part of the trusted boundary. Sandbox permissions, dependency requirements and process resource limits are unchanged.

**Checks and observed results:** build the worker, core/widgets, viewer, inspection CLI, `widget-test` and `markdown-model-test` through the existing configured component. `ctest --test-dir work/build-winixpreview -R '^(protocol|settings|markdown-model|widget)$' --output-on-failure` passes all four suites: protocol 7 QtTest results, settings 9, model 31, widgets 58 passed and one existing SMB-fixture skip. Model cases cover malformed/unknown/fractional/resource-bearing structures, inconsistent lists, forbidden controls and aggregate byte/block/run/cell/line budgets; literal markup is plain text. `python3 -B winixpreview/tests/integration.py work/build-winixpreview/winixpreview-inspect -v` passes all 38 methods, no skips. After the final list validation tightening, all four Markdown integration methods pass again. The widget regression `renderedFilesScroll(md)` now requires native text scrolling/font zoom and exactly one model response instead of page images. Focused wide/pane palette-selection-copy, invalid-model/literal-text and source-block cases pass at offscreen 100%, 125% and 200%, and in the native Wayland session (6 QtTest results per focused run). The copy check retains and restores clipboard data in memory.

**Visual QA and installation:** inspect synthetic dark/light captures at wide and narrow widths on native Wayland. Text retains its font size, Arabic and paragraphs wrap, selected words remain text, code shading is contiguous, and table headers/borders are visible and aligned. Captures and raw receipts remain private under ignored `work/qa-markdown-text-20261125`. Atomically install only the matching core/widgets shared libraries, sandbox worker and inspection CLI into the existing user-local Preview prefix, with original binaries and SHA-256 receipts retained. Installed checksums match the tested build. A copied widget test resolves installed libraries through `LD_LIBRARY_PATH` and the configured installed worker (no adjacent worker); all focused cases pass on native Wayland. The user-local inspection command passes all four Markdown integrations. Existing hosts need to close and reopen to load the updated libraries. No host/plugin rebuild, desktop preference change, package rebuild or public release is performed. The optional real SMB fixture remains untested. Run `python3 -B tools/check-public-source.py` and `git diff --check` for the final source/document checks; results are retained in the private verification receipt.

## 2026-11-25 11:26 — Group Defaults and File dialogs under the General suite tab

Time zone: Africa/Tunis (24-hour time).

**Request and naming:** move the separate File dialogs tab into the initial suite settings page and present both areas as labeled groups following the existing Interface form style. Name the combined tab General, retaining Defaults and File dialogs as the two group labels. Preserve the existing four controls, circular contextual-help buttons and directly visible session note.

**Implementation and porting:** in `src/settings/winixexplorersettingsdialog.cpp`, create `WinixGeneralSettingsPage` with a QFormLayout holding the existing `DefaultSettingsPage` and `FileChooserSettingsPage` instances. Use side labels and 24-pixel group spacing, without group-box frames or cloned controls. Both reusable page constructors accept an optional embedded presentation mode that removes their standalone margins and trailing stretch; standalone usage retains its prior layout. Remove the separate File dialogs tab. Keep both existing apply/defaults handlers and signals, and update `showWinixSettingsPage()` to find an embedded group's containing tab when validation fails. Saved keys, paths, values and integration behavior are unchanged. Refresh the existing tab assertions in Defaults/Copy checks and the README, identity, file-dialog usage and unreleased navigation text. Regenerate the consolidated host patch from the synchronized canonical/effective source.

**Verification and observed results:** rebuild the host, provider and affected settings targets. Existing Defaults results pass **8**, file-dialog settings **4**, and the four light/dark LTR/RTL Copy dialog rows plus hooks **6**, with zero failures/skips. A private fixture instantiates the real settings dialog, selects General, captures both groups in light/dark LTR/RTL modes and deliberately rejects a temporary FileChooser Apply request; verify that it reveals General and its visible error. Inspect the grouped layout and spacing against the requested form style. No new permanent test suite is added for the presentation change; existing layout expectations are updated. Captures and fixture state remain private rather than public product artwork.

**Installation and limits:** stage and atomically replace the user-local host/provider with checksummed backups and extend the authoritative full rollback receipt. Stop only the old chooser provider after checking it is idle. Preserve the running Explorer processes and all saved preferences; both current file-dialog integration flags remain enabled. Existing Explorer windows need reopening to use the new statically linked page. The complete Debian archive is not rebuilt, and no commit revision exists for this work.

## 2026-11-25 11:10 — Put file dialog explanations behind the shared circular information buttons

Time zone: Africa/Tunis (24-hour time).

**Request and implementation:** remove the inline explanatory paragraphs from File dialogs settings, place the relevant information behind a circled i beside each checkbox, and retain the sign-out notice directly on the page. Move the existing `InformationButton` implementation from the Defaults page into canonical `src/settings/informationbutton.h` and use that same component from both pages; do not duplicate its painting or contextual-help behavior. Its circle, letter, fixed size, palette colors and keyboard/screen-reader support are retained. In `src/filechooser/settingspage.cpp`, add contextual help rows for the existing checkboxes, preserving their object names and behavior. Keep defaults, custom-picker exclusions, restoration behavior, browser download prompting and toolkit/VM routing explanations in the matching help popups. The inline session note now accurately recommends signing out/back in for all applications and explains that reopening some applications is sufficient. After Apply, show only the short “Settings saved.” confirmation; errors remain visible when relevant. Update the existing saved-notice expectation and link the standalone settings test to the already-required KF6 WidgetsAddons component.

**Verification and observed results:** rebuild the host, provider, file-dialog settings test and Defaults test. Rebuilt file-dialog settings cases pass **4 QtTest results** and existing Defaults cases pass **8**, with zero failures/skips. The existing chooser suite also passes **16** results. No new unit test was added for this reversible presentation change. A private visual fixture using the rebuilt settings-page object captures light/dark LTR/RTL layouts and opens/captures both real KDE contextual-help popups. Inspect the rendered circle/letter, readable help text and directly visible session note. KDE's contextual help uses an InstantPopup menu, so the fixture captures/closes that menu through a timer inside its event loop. These private captures and logs remain local rather than product artwork.

**Installation and limits:** stage and atomically install the updated user-local host and provider with checksum-verified backups, updating the authoritative full rollback receipt. Stop only the previous idle chooser provider; leave the portal broker, running Explorer windows and other applications intact. Both saved integration options remain enabled, as before this UI adjustment. Existing Explorer processes need reopening to load the new statically linked settings page. No full Debian archive was rebuilt and no commit revision exists for this work.

## 2026-11-25 10:58 — Route Virtual Machine Manager local selection through the optional portal integration

Time zone: Africa/Tunis (24-hour time).

**Reason and observed cause:** the installed Virtual Machine Manager uses `Gtk.FileChooserNative` in `vmmErrorDialog.browse_local()`, so its local picker can use the existing Winix FileChooser backend. The current process had no `GTK_USE_PORTAL` flag, and both saved integration settings were off. The application is single-instance: another invocation normally relays to that existing process and cannot replace its environment. No replacement picker or upstream application patch is needed.

**Implementation and porting:** extend canonical `src/filechooser/integration.py` with `route_virt_manager_launcher()` and the fixed user-data `applications/virt-manager.desktop` target. Only the second existing toolkit option creates the override, when a launcher is present. Preserve the current entry's translated names, icon, arguments and desktop actions, prefixing only its main Exec with `/usr/bin/env GTK_USE_PORTAL=1`. Reject incompatible custom D-Bus-activated launchers before publishing changes. Add the narrowly allowed path to the existing journal/atomic transaction and rollback snapshots; disabling the toolkit option or full integration restores an untouched prior launcher exactly. When users edit the generated launcher later, retain those changes and remove only the owned prefix. Portal-only activation does not inspect or depend on an unrelated launcher symlink. Installation defaults remain off, and no files under `/usr/share/virt-manager` or the system application directory are modified.

**Tests and observed results:** Python tests pass **37**, including six new launcher cases for option scope/idempotence, exact custom restoration/arguments, later edit preservation, write-failure rollback, absent-app behavior and symlink rejection/portal-only independence. Extend the optional native test runner with `--virt-manager` and a test fixture importing the installed application's actual Browse Local helper, following its config import order rather than copying its implementation. Select a synthetic `.iso`, choose a folder and cancel without making a VM connection. The final installed-provider matrix passes **18 QtTest results**, chooser **16**, settings **4**, with no failures/skips. Fresh reconstruction matches **973/973** build-source files; the public-source inventory checks **681 files / 198 links** without errors. Installed helper and full rollback receipt checksums also match. Let queued Ribbon/list layout finish before taking the local fixture capture. A separate isolated real-manager startup through the generated desktop command verifies it inherits `GTK_USE_PORTAL=1` from a parent without that variable, using only libvirt's private `test:///default` connection. A real desktop Wayland probe calls the installed helper and confirms its request is exported by Winix; the probe closes only its own frontend request and exits its own fixture. Frontend Request.Close intentionally does not wait for a native response; ISO/folder/cancel return values are verified by the private native matrix. See [the sanitized validation](validation/2026-11-25-virt-manager-file-dialogs.json).

**Installation and activation:** atomically install the updated user-local integration helper with checksum/backup evidence and extend the original full rollback receipt. Enable the portal and toolkit options to perform the requested support, creating their managed user-local files and the VM launcher override; refresh the desktop application cache. These choices remain reversible through the existing settings. Preserve the already-running user manager and real VM state. It must be exited with File → Quit (Ctrl+Q), then reopened from the application menu once; merely opening another copy can contact the old process. No blanket desktop restart is performed. Private traces/captures stay under local QA work, outside public source.

**Limits:** the custom storage pool/volume browser remains application-owned; selecting files on remote hypervisors is not newly implemented. The full Debian archive is not rebuilt. No commit revision exists for this work.

## 2026-11-25 10:49 — Blend formatted Markdown into the preview theme

Time zone: Africa/Tunis (24-hour time).

**Reason and behavior:** the Markdown worker painted every page white and the widget applied a second white backing. Formatted `.md`/`.markdown` pages now return transparent RGBA and blend into the preview window. Text and links follow the page view's palette; code and table headers use subtle derived shading, with visible table borders. Keep the existing paginated layout and source access. The visual audit exposed a leading empty paragraph in Qt's first table header; remove that import artifact, align header paragraphs and emphasize the header row in the rendered document only.

**Implementation and porting:** `winixpreview/src/worker/markdown.cpp` adds bounded opaque palette-color parsing, `applyPalette()` and `styleTables()`, uses `QAbstractTextDocumentLayout::PaintContext` for inherited text colors, replaces imported explicit blue link brushes, and paints onto transparent pixels. Apply layout-affecting table formatting before calculating page count; subsequent palette changes adjust colors with the same geometry. `PreviewWidget::Private` in `src/widgets/previewwidget.cpp` sends optional `markdownPalette` background/text/link values with Markdown render requests, selects transparent backing and discards replies carrying older colors. The worker echoes that object. `PageView` in `src/widgets/pageview.{h,cpp}` invalidates palette-sensitive rasters on `PaletteChange` while retaining the outstanding request; supplying a null obsolete image releases it without caching. Other preview types retain their prior presentation. No public PreviewWidget API or parser/sandbox permissions change. Update the component README and architecture/protocol documentation. There is no commit revision for this work.

**Reproducible checks and observed results:** build the existing configured component with `cmake --build work/build-winixpreview --target winixpreview-worker widget-test winixpreview winixpreview-inspect --parallel 4`. Run `ctest --test-dir work/build-winixpreview -R '^(protocol|settings|widget)$' --output-on-failure`: all three suites pass; protocol has 7 QtTest results, settings 9, and widgets 57 passed with one expected SMB fixture skip (`WINIXPREVIEW_TEST_NETWORK_URL` is unset). Run `python3 -B winixpreview/tests/integration.py work/build-winixpreview/winixpreview-inspect -v`: all 36 methods pass without skips. The new `markdownFollowsPalette` wide/pane cases assert transparent page pixels, theme text/link colors, absence of opaque white, background blending, dark/light/dark cache refresh, and an in-flight palette change retaining worker, scroll and zoom. Those cases plus `markdownSourceKeepsItsChunkDuringPageRendering` pass at offscreen scales 100%, 125% and 200%, and on the native Wayland desktop. `git diff --check` passes. The final public-source checker reports 680 files / 196 Markdown links, no errors.

**Visual QA and local installation:** inspect native Wayland captures for dark and light wide windows and narrow preview panes, including Arabic, headings, links, code, lists and tables. The white sheet is absent and both header cells align. Captures use synthetic fixtures and stay under ignored `work/qa-markdown-theme-20261125`; they are not public artwork. Atomically replace only the user-local worker and widgets library in `work/install-winixpreview`, retaining prior binaries and SHA-256 receipts. Both installed checksums match the build. A copied test executable with `LD_LIBRARY_PATH` pointing at that install and no adjacent worker resolves the installed libraries and configured installed worker; both visual cases and the existing Markdown source case pass on native Wayland (5 QtTest results, zero failures/skips). Already-open hosts must be closed and reopened to load the updated shared library. The Debian package is not rebuilt. Real SMB fixture testing remains outside this local change.

## 2026-11-25 10:41 — Compact the file chooser footer to two standard rows

Time zone: Africa/Tunis (24-hour time).

**Request and implementation:** place the existing file-type control and Open/Save/Cancel buttons on the same row beneath the full-width file-name field. In canonical `src/filechooser/dialog.cpp`, `Dialog::Dialog()` adds a `QHBoxLayout` as the File type form field, puts the filter at its leading edge and the existing button box at its trailing edge, with a stretch between them. Remove the separate button-box row. Application-supplied choice controls retain their existing form rows and behavior; selection, validation, portal routing and opt-in preferences are unchanged. Synchronize the canonical addition to both effective host sources; no host patch regeneration is required for this addition-only change.

**Verification:** rebuild `winixexplorer-filechooser` and `winixchoosertest`. Existing chooser checks pass **16 QtTest results**, settings **4**, and the real desktop Wayland UI/search/preview check **3**, with zero failures/skips. Inspect the fixture-window capture: file name occupies the first row; File type and confirmation/cancel buttons share the second, without overlap. No new test was added for this reversible layout-only adjustment. Stage the installation, atomically replace only the user-local provider, verify its checksum and extend both existing installation/rollback receipts while retaining backups. Stop the old provider only after verifying no active chooser requests; the broker and other applications remain running, and the next request activates the updated binary. Full Debian packaging and additional platform/layout variants were not repeated for this change. Private screenshots, build/test logs and installation evidence are retained under the footer QA work directory. No commit revision exists for this work.

## 2026-11-24 21:25 — Reuse the existing Explorer main window for portal selection

**Reason and correction:** the previous chooser reused only `WinixExplorerView` and added a separate, simplified toolbar. Its browser transport worked, but that did not satisfy the requested Explorer interface. Replace that shell with `Dialog : WinixExplorerMainWindow` in explicit `WindowMode::FileChooser`; do not reproduce the Ribbon, navigation/search, tab UI, Places, Preview or Details implementation. Retain the FileChooser backend protocol, validation and the existing opt-in settings/routing/rollback helper.

**Code and porting:** `src/winixexplorermainwindow.{h,cpp}` adds a mode defaulting to FileManager, forwards selection activation from `WinixExplorerViewContainer`, keeps main-window new-window requests in chooser tabs, and prevents chooser tab-session/main-layout autosave. Ordinary manager behavior retains the default mode. `src/winixexplorerviewcontainer.{h,cpp}` selects files instead of launching them or browsing archives in chooser mode; real directories retain navigation. `src/filechooser/dialog.{h,cpp}` now adds only the caller's selection footer, filters/choices, acceptance and cancellation to that actual main window. Refresh the active view and selection policy across tabs, keep absolute local paths for search results, and preserve the application's request title during navigation. Guard completion so repeated cancellation emits one response. `portal.cpp` listens to the chooser's completion signal. Its caller/handle bounds and service lifetime protections remain in place.

Move the existing appearance/menu initialization out of `src/main.cpp` into canonical `src/plugins/applicationui.{h,cpp}`, called by both entry points. The provider links the existing `winixexplorerstatic` main-window target; remove its redundant resource compilation. It also calls the existing Recycle Bin translation initialization and uses the Explorer display name. No second Ribbon/search/preview source tree is introduced. The reconstruction patch contains only host adaptations; canonical additions remain readable overlays.

**Verification and observed results:** extend `tests/choosertest.cpp` to require real component plugins, compare manager/chooser Ribbon tabs and preview widget class, submit a real Ribbon search, choose its local result, handle tab navigation/cancel-once and select archive/script/desktop-file names without launching them. Wait for the actual directory and debounced selection signals; an initial test incorrectly used `markUrlsAsSelected()` after loading, which only schedules selection for a subsequent load. Normalize accelerator markers when comparing tab labels across focus changes. The final chooser suite passes **16 QtTest results**, settings **4**, and native GTK 3/Qt 6/Brave integration **15**, with no failures/skips. Repeat the native matrix against the installed provider and private plugin root: **15** pass; assert its process maps include the original Ribbon/Preview/Experience modules and its PID survives six early request cancellations. A real desktop Wayland run with a disposable profile passes **3** results, requires `previewReady` for a text fixture, captures only its own widgets and successfully selects the search result. Seven existing manager regression results pass for search-tab closing, split-view activation, file selection and session saving. Python tool/payload/routing tests pass **31**. Fresh reconstruction matches **972/972** build-source files. The public-source inventory checks **679 files / 195 links** without errors. See [the sanitized validation](validation/2026-11-24-file-dialog-main-window.json).

**Installation and preferences:** stage and atomically install the host/provider plus the existing built Ribbon, Explorer Experience, Preview, Context Menu and This PC plugin artifacts into the user-local private plugin directory. Verify checksums and extend the existing complete rollback receipt while retaining its original backups; keep additional before/after evidence under private QA work. With no active FileChooser request, stop only the previous provider; leave the broker and other applications running. A disposable Brave browser in the current desktop session reaches the installed provider and loads its existing Ribbon/Preview/Experience modules; its own shutdown cancels its request. The saved integration flags were already **off/off** before this work (state timestamp predates the baseline); preserve them and all personal browser preferences. The broker still cached its previous Winix choice, so live routing success does not imply those saved flags were re-enabled.

**Limits:** the full Debian archive is not rebuilt. These checks cover the recorded desktop/native environments and fixtures; custom pickers, raw remote selections, Qt 5 and sandbox-specific Flatpak/Snap grants retain their documented limits. No commit revision exists for this work. Screenshots and workstation/process records stay local outside the public source.

## 2026-11-24 17:48 — Diagnose saved file chooser settings and repair provider lifetime

**Reason and observed cause:** after enabling both chooser options and reopening Brave, the user still saw the previous behavior. Read-only inspection confirmed the Winix preference and toolkit routing files were saved, while the live broker still had the same process started before the provider was installed. Reopening the browser did not reload its cached backend selection. The current Brave profile did not explicitly enable the download-location prompt; Chromium's default for that preference is false. Normal downloads can therefore bypass every chooser. Browser preferences and personal tabs were preserved.

**Live repair:** inspect the request/session object trees for actual exported Request/Session interfaces, ignoring stale empty namespace containers. With no active objects, restart only the user's portal broker, retaining other applications and their processes. Verify OpenFile and SaveFile reach Winix on the real desktop bus, then repeat six open/save cancellations with the installed provider retaining the same process. A disposable Brave profile on the current Wayland desktop, using the unchanged session toolkit environment, also reaches the Winix provider. Closing only that fixture browser cancels its own request through the broker.

**Code and checks:** align `filechooser/main.cpp` with KDE's provider lifecycle: set `AA_DisableSessionManager` before QApplication and disable quit locks, preventing final KIO job/locker cleanup from ending a provider whose dialog has closed. Live early-close probes exposed provider PID replacement; a slower close did not always reproduce it. Extend `externalProviderActivation()` in `tests/nativeintegrationtest.cpp` to keep directory work busy and require the same process through six open/save requests. In `FileChooserSettingsPage`, add a plain-text saved notice after successful Apply, hide it on unsaved changes, and explain both portal reload and automatic-download behavior. Extend `tests/settingspagetest.cpp` for its visibility. The host/provider and settings tests rebuild and stage successfully. The isolated native matrix passes 15 QtTest cases, chooser/broker cases 13 and settings cases 4; registered CTest and all 31 Python regressions pass.

**Installation and limits:** atomically update the user-local host and provider with backups and checksum receipts, and update the original installation manifest so its complete rollback remains valid. Preserve the user's enabled choices. The live installed process handles six repeated requests without exiting, and the actual-session browser routing probe passes. The safer default still requires a new desktop session for all ordinary GTK/Qt launchers to inherit the second option; no blanket live environment rewrite or forced browser restart is performed. See [file dialog usage](file-dialogs.md). No commit revision exists for this work.

## 2026-11-24 17:12 — Add optional file selection through the desktop portal

**Reason and authorized scope:** implement a Winix file chooser for compatible browsers and common applications, using shared Winix code rather than a duplicate file manager. Make integration explicitly optional and reversible. Custom application pickers remain outside this work.

**Implementation:** canonical `changes/additions/src/filechooser/` contains the shared-view dialog, FileChooser backend, D-Bus registration, user-local integration/rollback helper, launcher, settings page and isolated tests. The dialog links the existing private view library, supports OpenFile/SaveFile/SaveFiles, folders, multiple selection, filters, application choices, Unicode, extension suggestions and replacement confirmation. It returns local filesystem paths, including mounted network locations. Requests are accepted only from the broker; handles and input sizes are bounded and pending dialogs cancel on request close or broker loss. No test selection hook is included in the service.

**Configuration and packaging:** Configure → Winix → File dialogs has two off-by-default options: choose Winix as the FileChooser provider, and route additional standard GTK/Qt dialogs through the portal. Only the FileChooser backend preference changes. Other portal interfaces retain their providers. The helper journals atomic user-local writes, refuses symlink paths and restores owned values without overwriting later unrelated edits. A desktop session restart applies either activation or deactivation; no live desktop services are automatically restarted. Qt routing uses Debian's official platform theme package. Host CMake/settings integration and complete-package payload/dependency checks include the new component; `tools/update-host-patch.py --source-dir` supports isolated reconstruction work.

**Shared filtering and porting:** add `setItemFilter()` through `src/views/winixexplorerview.{h,cpp}`, `src/kitemviews/kfileitemmodel.{h,cpp}` and `src/kitemviews/private/kfileitemmodelfilter.{h,cpp}`. The optional predicate supports portal unions of glob/MIME patterns, MIME wildcards and directory-only selection. Ordinary name-filter behavior is retained. The chooser also uses single/multiple selection policy, plain text for application-provided labels and a bounded request text budget. User-local development stages the matching official Qt portal plugin and notice in a private Winix directory; the helper retains existing plugin search paths when enabling it.

**Observed verification:** the isolated Release host/provider build and staged host installation pass. Fresh pinned-source reconstruction matches **970/970** effective/build-source files. Public-source inventory checks **675 files / 191 links** without errors; the registered isolated CTest also passes. Python tool/payload/routing tests pass **31/31**; chooser/broker QtTest cases **13/13**; settings Apply/Defaults/rollback **4/4**. The real broker matrix passes **15/15** cases both on Xvfb/X11 and virtual KWin/Wayland: GTK 3 and Qt 6 open/save/folder/cancel, Brave real file input/download/cancel, the public SaveFiles protocol, and D-Bus activation/cancellation of the actual provider. Repeat X11 checks use the installed provider and its installed service/portal metadata. Installed helper activation/toolkit routing/rollback and executable library resolution pass. Additional host regressions pass: Defaults **8**, headers **63**, selected model-filter cases **5**; Copy settings **13** with **20** existing real-backend skips, and This PC navigation **5** with **8** existing optional-plugin skips. These skips are not reported as passes.

**Installation and limits:** atomically install and checksum the user-local host/private view library, provider, integration helpers and metadata, retaining a manifest, file backups and rollback utility in private QA evidence. Both actual desktop integration flags remain **off**; no live portal or desktop services are restarted. No system package is installed. The full Debian archive is not rebuilt in this work; its host staging, payload requirements and dependency checks are verified. Sandbox-specific Flatpak/Snap grants and Qt 5 are unverified. Virtual KWin logs software-renderer framebuffer warnings; the Wayland checks establish functional transport/activation, not hardware pixel fidelity. See [the exact validation record](validation/2026-11-24-file-dialogs.json) and [usage/architecture](file-dialogs.md). No commit revision exists for this work yet.

Historical workstation logs, source/binary backups and captures are retained locally and intentionally excluded from the public source. [CHANGELOG](../CHANGELOG.md) records release status.

## 2026-11-24 16:42 — Add opt-in Defaults controls under Winix settings

Time zone: Africa/Tunis (24-hour time).

**User request and behavior:** add a Defaults tab inside the existing Winix settings page, with two independent, initially unchecked options: “Make Winix Explorer the default file manager” and “Open Winix Explorer with Meta+E”. Meta is the KDE key name. Preserve the user's existing default file manager and shortcut until they explicitly enable an option and press Apply or OK. Cancellation and simply opening the settings page have no system-setting side effects. Both explanatory texts are available only through adjacent, keyboard-accessible circular information buttons; there is no static description paragraph. Turning an enabled option off restores the previously saved setting while respecting a later change made elsewhere.

**Implementation and porting:** add canonical `src/settings/defaults/defaultsettingspage.{cpp,h}` and `desktopintegration.{cpp,h}`. `DefaultSettingsPage` integrates with the dialog's Apply/OK, failure navigation and Restore Defaults handling; `InformationButton::paintEvent()` draws the palette-aware circular i instead of relying on a theme that may provide a square information glyph. Extend the effective host's settings dialog, `src/CMakeLists.txt`, test CMake configuration and `src/main.cpp`; regenerate `changes/patches/winixexplorer-host.patch.xz`. The first tab is Defaults, followed by the existing suite tabs; update the existing Winix Copy tab-order regression accordingly. README, CHANGELOG and the identity/runtime guide document the controls.

The UI saves each changed option through the actual executable's internal `--configure-desktop-integration` mode before GUI/desktop-instance initialization. Restore desktop config/data/cache/state homes and original config/data search paths in that subprocess. `run-winixexplorer.sh` now exports the original search paths alongside its existing desktop-home values, so the native association is written to the desktop rather than the isolated development profile. Preference flags and narrowly scoped restoration records are stored in the desktop's `winixexplorer-integrationrc`, `DesktopIntegration` group, with both flags false by default. A lock serializes settings writes. The default-manager control uses `KApplicationTrader::setPreferredService` plus a KDE cache rebuild; preserve only the directory association and embedding entries that operation changes, retaining unrelated file associations. Read back the saved association directly because a trader instance can temporarily retain the prior cache after an external rebuild.

The shortcut control uses KGlobalAccel's public `actionList`, `shortcutKeys`, `doRegister` and `setShortcutKeys` D-Bus operations for the registered `org.winix.Explorer.desktop` `_launch` action. Each native sequence carries exactly four integers, padding unused positions with zeros; preserve full multi-key sequences and the previous owner's other bindings. Enabling explicitly moves Meta+E to Winix without selecting a default file manager. Disabling restores its prior owner if the key still belongs to Winix or is unassigned. A failed assignment restores the displaced binding, reports the error and retains the draft for retry. KGlobalAccel owns session persistence; this does not add an always-running Winix helper or a default shortcut declaration to the desktop entry.

**Verification and observed results:** the new `defaultsettingstest` passes **8/8 QtTest results**, covering initially unchecked/enabled controls, cancellation/no-op Apply, the two contextual information buttons, independent MIME and shortcut changes, reopening, Restore Defaults, rejected shortcut assignment with rollback/retry, preserving external changes, tab integration and LTR/RTL layout. Existing `winixcopysettingspagetest` passes **13 results**, with **20 explicit skips** for optional real Copy-backend checks not enabled in this fixture; its four light/dark LTR/RTL settings-dialog rows pass. Existing `thispcappearancetest` passes **7/7 results** with staged plugins. The host and affected test targets compile without new compiler warnings. The current Python publication/payload tool suite passes **27/27**. Shell syntax and whitespace checks pass.

A separate private D-Bus session and extracted Xvfb server exercise the installed KDE 6.3 shortcut daemon without accessing the user's keyboard/session services. Verify Meta+E changes from the synthetic Dolphin entry to the synthetic Winix entry, invoke the assigned native launcher and observe its fixture marker, restart the daemon and verify the key still belongs to Winix, then disable the option and verify Dolphin's binding returns. During this shortcut cycle the MIME association file remains byte-identical. Separately enable and disable the file-manager option and confirm `xdg-mime query default inode/directory` returns Winix and then the original Dolphin entry. These checks pass against the actual daemon and native application registry. No Xvfb system package is installed; QA extracts its Debian archive privately.

**Diagnostics retained:** the initial association check read an existing trader cache immediately after the rebuild; verify the persisted native entry instead. The initial private runtime paths were too long for KIO local sockets; use short private runtime directories and rerun the affected settings suites successfully. The first native daemon probe exposed a fixed-width D-Bus sequence requirement that the mock did not enforce; correct both serializations to four integers, then pass the mock and actual-daemon checks. This crash occurred only in the disposable test daemon. Replace an empty qdbus object-path rendering in the harness with discovered component paths. Initial host-patch generation rejected temporarily unsynchronized canonical additions from concurrent local work; rerun after synchronization. Preserve the diagnostics and do not count the earlier failures as passes.

**Reconstruction and delivery:** a fresh reconstruction succeeds and matches **11/11 affected host, build and test files** byte for byte. Public-source checks pass for **670 files** with no errors. Atomically replace only the existing user-local development executable with the tested build after preserving its previous bytes under ignored QA evidence; installed and tested SHA-256 match, and dependency resolution passes. The installed internal helper correctly rejects an invalid request without creating integration preferences. Hashes of the actual user's MIME-association file, global-shortcut configuration and Explorer desktop entry remain unchanged; no new integration preference file is created for the user, so both new options remain unchecked. Existing windows must all be closed and reopened to load the updated executable. No release package is rebuilt or published, and no commit revision exists.

Private logs, regression/native results, screenshots, extracted test tools, original executable, installation receipt and reconstruction comparison are retained under ignored `work/qa-defaults-settings-20261124/`. The source test and native registration/action checks do not claim a physical key press in the user's desktop or full application-suite certification.

## 2026-11-24 16:21 — Register Winix as an available default file manager

Time zone: Africa/Tunis (24-hour time).

**Reason and authorization:** make Winix Explorer selectable as the default file manager. Registration makes the application available for explicit selection; it does not replace the user's current default.

**Root cause and implementation:** `run-winixexplorer.sh` generated its development-owned desktop entry from `changes/additions/packaging/debian/org.winix.Explorer.desktop` but removed both `Exec` and `MimeType`. The package template already included `MimeType=inode/directory;`. Preserve the MIME declaration when substituting the checkout-specific `Exec` command, retaining the `FileManager` category. Refresh the application MIME cache with `update-desktop-database` when available after an actual desktop-entry replacement; report a refresh failure without preventing application startup. Preserve unchanged entries without rewriting them and leave desktop entries without the development ownership marker intact. Regenerate the existing user-local entry through the corrected launcher and rebuild the session's KDE application cache. No application binary or plugin rebuild is required.

**Observed verification:** a Qt/KF6 probe using `KApplicationTrader` and the same category, nonempty executable and directory MIME criteria as Plasma's component chooser excludes Winix before the fix and includes `org.winix.Explorer.desktop` afterwards. The live preferred service remains Dolphin. In private XDG configuration/data/cache/state directories, select Winix through `KApplicationTrader::setPreferredService`, rebuild the KDE cache, and confirm both the preferred service and `xdg-mime query default inode/directory` return `org.winix.Explorer.desktop`. Hash all existing user MIME-association configuration files before and after; their bytes remain identical. The probe and cache commands use unavailable session/system bus addresses, avoiding desktop-service activation. The initial isolated selection fails because the private profile lacks `applications.menu`; installing the existing synthetic `tools/fixtures/winix-test-applications.menu` fixture into that profile resolves the harness issue, and the selection/persistence checks pass.

Launcher checks pass for first registration, upgrading a previously generated entry without MIME support, preserving an unowned custom entry, leaving an unchanged entry's timestamp intact, and passing a folder URI containing spaces unchanged to the selected executable. `desktop-file-validate` passes for the generated synthetic and actual entries. `sh -n run-winixexplorer.sh` passes. The existing publication/package unit checks pass **18/18** with `python3 -B -m unittest discover -s tests -v`. Source checks pass for **646 files and 184 Markdown links**, with no errors, and `git diff --check` passes. AppStream validation still exits 3 for the existing `url-homepage-missing` warning; validation of the saved prior metadata produces the same warning. No public homepage was invented.

**Reproduction and limits:** start `./run-winixexplorer.sh` normally, reopen Plasma System Settings → Default Applications → File manager, select Winix Explorer and apply. The CLI KDE probe verifies the actual application registry and isolated default persistence; this work does not claim a screenshot of the settings UI, interactive file-operation coverage or a newly built release package. Private probe source, generated profiles, before/after registry output, launcher diagnostics, association hashes and original metadata are retained under ignored `work/qa-default-filemanager-20261124/`. No commit revision exists yet.

## 2026-11-24 15:27 — Condense the feature inventory into a readable overview

Time zone: Africa/Tunis (24-hour time).

**Reason and scope:** the user accepted the exhaustive inventory as a starting reference but requested a much shorter feature document, merging similar items into descriptive sentences and targeting two to six pages. Preserve the detailed research before editing; focus the reader-facing overview on current capabilities and their benefits rather than individual controls, geometry, repair history or deferred work.

**Documentation:** copy the complete 11,992-word `features.md` to `features.full.md` without changing its bytes (SHA-256 `4d38820a07460c3158061519ad183b3de24dcdc780251dcd1c6cc7c3daeb7fe0`). Replace `features.md` with 1,358 words, nine sections and 40 grouped feature bullets: interface/navigation; Ribbon; views/organization; file operations; search/history; This PC/storage; Details/checksums/Recycle Bin; Preview; settings/companions/availability. This reduces the word count by 88.7 percent, to an estimated four to five ordinary document pages; Markdown itself has no fixed pagination. Retain the significant dependency and capability limits, group Preview formats by use, mention the existing independent optional companions, and link the full inventory for review. Leave README and its original snapshot untouched; merging the reviewed feature text into README remains separate work.

**Verification:** the detailed inventory's digest matches its pre-edit bytes. UTF-8, final newline, trailing whitespace, the summary's section/bullet counts and its under-1,500-word budget are checked. `git diff --check` passes; `python3 -B tools/check-public-source.py` checks 646 files and 184 Markdown links with zero errors. All 11 existing publication/helper regression tests pass with `python3 -B -m unittest discover -s tests -p test_publication.py -v`. No application source, preferences or runtime behavior changes are involved; no runtime GUI suite was run. No commit revision is available.

## 2026-11-24 11:59 — Keep the README companion description focused on existing projects

Time zone: Africa/Tunis (24-hour time).

**Reason and wording:** the user requested a small correction: do not describe future projects or plans; existing local companion projects may be mentioned independently. In `README.md`, describe Winix Copy and Winix Desktop as independently maintained optional applications, without making them Explorer build or usage requirements. Remove the announcement about future product screenshots. Retain the existing KDE manual-image provenance sentence in Source and licenses, where it belongs. Preserve `README.old.md` as the original snapshot and leave the feature-review draft unchanged.

**Verification:** the exact replacement paragraph and relocated attribution were inspected. `git diff --check` passes; `python3 -B tools/check-public-source.py` checks 645 files and 178 Markdown links with zero errors. This is a wording-only change; no runtime tests were run. No commit revision is available.

## 2026-11-24 11:56 — Introduce Explorer and prepare a detailed feature-review draft

Time zone: Africa/Tunis (24-hour time).

**Reason and authorized scope:** the user requested a temporary README introduction and a separate feature inventory for review before incorporating its final wording into README. The follow-up explicitly requires individual descriptive entries for every feature and improvement, including small appearance and interaction details, without consolidating them into broad marketing phrases. Development chronology remains separate.

**Documentation:** preserve the complete starting README as `README.old.md`; its SHA-256 is `5b645a970f62d144308df10a175cb0b8aff7f92b030683d921af459a7bc5eb39`. Rewrite only the introduction of `README.md` around Dolphin with a Windows 10 File Explorer-inspired interface and user experience, its everyday capabilities and Winix Preview as an official component. Link the separate `features.md` review draft. Preserve all existing release, component, build, package, testing and licensing content below the introduction. No application source, installed program or user preference changes are part of this work.

**Inventory and evidence:** `features.md` contains 1,212 current-capability and behavior entries before its review-limit sections, deliberately retaining atomic details for later editing. It covers inherited file-management basics, title bars, colors, scrollbars, tabs, Ribbon commands and customization, navigation, layouts and columns, sorting, selection, creation, naming, menus, shortcuts, history, search, Recycle Bin, local/removable/encrypted/network storage, favorites, This PC presentation, Details/checksums/status, pane switching, all documented Preview families, settings, error handling, Copy integration and installation choices. Consult the current component guides, command profiles, relevant source, the comprehensive audit and retained historical Explorer/Preview logs. Label inherited behavior and optional companions appropriately; put known limits, retired behavior and deferred work in separate sections rather than advertising them as available features. This is the first review draft, not fresh runtime certification of every inventory entry.

**Checks:** all 11 existing publication/helper regression tests pass with `python3 -B -m unittest discover -s tests -p test_publication.py -v`. The old README digest, unchanged content from the existing Release paragraph onward, UTF-8, final newlines, fenced-block balance and absence of trailing whitespace in all three documentation files are verified. `git diff --check` passes. `python3 -B tools/check-public-source.py` checks 645 files and 177 public Markdown links with zero errors. No GUI/runtime suite was run for this documentation-only change. No commit revision is available.

## 2026-11-24 11:20 — Allow larger standalone images within the existing Preview sandbox

Time zone: Africa/Tunis (24-hour time).

**Reason and behavior:** a readable 8639 by 4881 RGB PSD needs approximately 161 MiB for its full-frame image allocation and was rejected by the 96 MiB Qt guard before it could be reduced for the preview. Use a scoped 192 MiB guard for all standalone Qt image reads, extending the previous AVIF/HEIF/HEIC/TIFF/WebP allowance to PSD, PNG and the other standalone image readers. The worker-wide default stays at 96 MiB for embedded images outside that scope, including comic pages and media covers. The 512 MiB process-tree memory ceiling, disabled swap, request deadlines, output pixel budget, input limits and non-image backend limits remain unchanged.

**Implementation and porting:** make `StandaloneImageAllocationLimit` in `winixpreview/src/worker/rendering.{h,cpp}` format-independent, retaining its save/restore lifetime. Update its callers in `image.cpp` and the Qt TIFF fallback in `magick.cpp`; document the narrower default in `main.cpp`. Update Preview's architecture and security allocation tables. The image backend alone opts into the larger budget; do not globally replace the worker's 96 MiB default. The change is internal to the worker and needs no protocol, shared-library, host or addon interface change.

**Regression checks:** `tests/integration.py` creates small, compressed synthetic PNG/PSD fixtures with large decoded frames. Both formats reproduce the original failure against the previous worker. After rebuilding, approximately 161 MiB images render within the existing 16 MiB reply budget, 200 MiB frames are rejected even with a tiny requested output, truncated inputs produce controlled decode errors, and a large PNG inside a comic archive retains the 96 MiB guard. The complete sandbox integration run passes **36/36 methods with no skips**, including Word, PDF, PowerPoint, spreadsheets, video, audio, TIFF, SVG and image-content detection. Protocol and settings CTest suites pass **2/2**. Reproduce with `python3 -B winixpreview/tests/integration.py work/build-winixpreview/winixpreview-inspect -v` and `dbus-run-session -- ctest --test-dir work/build-winixpreview --output-on-failure -R '^(protocol|settings)$'`. The existing local build requires its Rust toolchain directory on `PATH` when rebuilding the static Office backends.

**Resource measurements and installation:** all **15 local PSD inputs** render through the real systemd/Bubblewrap launcher. The reported PSD succeeds at requested widths 1000 and 8192; the larger request is bounded to 2724 by 1539 output pixels. Its measured cgroup peak is approximately **414 MiB**, including decoder scratch allocations. Exact-192-MiB synthetic PSD and PNG frames also succeed, with peaks of approximately **492 MiB** and **268 MiB** respectively. All measured scopes retain `memory.max=536870912`, `memory.swap.max=0` and zero memory-limit/OOM events. These measurements explain why the individual allocation guard is not the total decoder memory budget; they do not guarantee that every file below the guard will fit. After the checks, atomically replace only the installed user-local worker, preserving its previous binary and a checksum-checked rollback script. Installed CLI regression checks pass **2/2**, and both requested widths of the reported PSD render through the installed worker. The installed worker matches the tested build's SHA-256 `67421a5d17a4f217cbe331dc319ae52d03821ae13528a1690c24845b518f8220`.

**Evidence and scope:** build/test logs, cgroup measurements, source snapshots, worker backup, installation receipt and guarded rollback are retained under ignored `work/qa-image-allocation-20261124`. Generated fixture setup diagnostics are retained separately and are not counted as successful tests. No Debian package was rebuilt, no full GUI/native-display suite was rerun, and no personal settings, existing windows or source PSDs were changed. New selections launch the updated worker. No commit revision exists yet.

## 2026-11-24 11:13 — Inset Navigation contents and pull item rows back two pixels

**Reason and final behavior:** the section chevrons appeared too close to the screen edge. Move the Navigation contents eight logical pixels inward, then move ordinary item rows two pixels back toward the leading edge. The resulting LTR deltas relative to the preceding installed version are **+8 px for section labels and chevrons**, and **+6 px for item icons and text**. Mirror the leading insets for RTL. Section fonts, colors, vertical positions and collapse state remain as configured.

**Implementation and porting:** edit only the canonical `changes/additions/src/panels/places/sidebarlayout.h` layout values: `ItemLeadingMargin` 20 to 26 and `GroupOutdent` 8 to 6. The existing formula yields `GroupLabelInset=26` instead of 18 and `GroupChevronInset=16` instead of 8. The same delegate continues to reserve the gutter inside the viewport and paint state chevrons before section labels. Synchronize the effective header in `work/source/src/panels/places/`. Update the existing `sidebarlayouttest.cpp` capture rectangles and its gutter comment for the resulting positions; no additional tests or production logic are needed. These files are canonical additions, so the consolidated host patch is unchanged; verify a fresh reconstruction with the current additions instead. No Context Menu command or dependency changes; the protected historical Word review was not accessed.

**Observed verification:** the host build succeeds. The existing focused Sidebar suite passes **11/11 QtTest results, exit 0**, including expanded/collapsed and hovered/non-hovered chevrons in Dark/System, LTR/RTL and 1x/2x rendering. The actual-interface color/layout suite passes **3/3 results, exit 0** across its Dark and native System scenarios. Compare the saved before/after rendered pixels at both 1x and 2x: the section-label and chevron ink shifts exactly eight logical pixels, ordinary item-text ink shifts exactly six, and all measured vertical bounds are identical. Retain the measured bounds in ignored `work/qa-sidebar-insets-20261124/pixel-comparison.json`. Tests use the existing restricted private bus and short disposable profile paths, without starting desktop services or accessing the real system bus.

**Delivery:** stage the rebuilt host with DESTDIR, preserve the previous installed executable under the task evidence directory and atomically replace only `~/.local/libexec/winixexplorer`. The installed bytes match the staged executable and its `--version` smoke test succeeds. Existing windows stay open and must be reopened to load the updated insets. The task's source before-copies, private captures, build/test/reconstruction logs and installation hashes are retained under ignored `work/qa-sidebar-insets-20261124/`. No plugin, Debian package or public release was rebuilt, and no commit revision exists yet.

## 2026-11-24 11:09 — Keep state chevrons before Navigation section labels

**Reason and behavior:** apply the user's correction that a section's two-stroke chevron belongs immediately to the left of its heading in the English/LTR Navigation pane, rather than at the far right. Always paint it for both expanded and collapsed sections, independently of hover or selection. Expanded sections show a downward open chevron; collapsed sections show an inward horizontal chevron. The leading position and collapsed direction mirror naturally for RTL interfaces. Retain the previously approved colors, fonts, item inset, group-label outdent and persistent collapse behavior.

**Implementation and porting:** in the effective host `src/panels/places/kio/kfileplacesview.cpp`, `KFilePlacesViewDelegate::drawSectionHeader()` uses the canonical `GroupLabelInset=18` and `GroupChevronInset=8` constants from `changes/additions/src/panels/places/sidebarlayout.h`. Paint the heading after the chevron and use the existing unconditional state-dependent polyline. Move the former outer viewport gutter inside the viewport: `PlacesPanel::PlacesPanel()` sets zero viewport margins, while `paint()` reserves the full `ItemLeadingMargin=20` within each item body. Thus the LTR title and item positions are preserved while the chevron's preceding space is paintable and clickable. Explicitly use the supplied option's layout direction on the painter for consistent native and image rendering. No Context Menu actions, settings defaults, dependencies, bookmark visibility or transfer behavior changed. The historical Word review was not accessed.

**Verification:** rebuild the host and extend canonical `sidebarlayouttest.cpp` with `chevronPositionAndState` data for Dark/System and LTR/RTL. At scale factors 1 and 2, verify painted chevrons precede the text, no chevron remains at the opposite edge, expanded/collapsed images differ and hover leaves each icon unchanged. Retain sixteen private expanded/collapsed raster captures and visually inspect the LTR state pair. The complete focused Sidebar suite passes **11/11 QtTest results with exit 0**, including prior pointer/keyboard/collapse persistence and removed-Folders checks. The existing actual-interface color suite passes **3/3 results with exit 0** across its Dark and native System scenarios; its widget captures verify the complete layout. Initial test executions passed assertions but exposed a fixture shutdown error from pending singleton KIO directory listings after QApplication destruction. The test fixture now stops its own singleton listings and drains deferred deletion before application teardown; the final run exits normally. No production KIO lifecycle code was changed. Tests use the same restricted private session/system-bus setup and short disposable paths as the preceding Navigation work.

**Delivery and reproducibility:** synchronize the canonical header/test overlays, regenerate the consolidated host patch and verify fresh reconstruction. The task evidence is in ignored `work/qa-sidebar-chevron-20261124/`, including exact source before-copies, build/reconstruction/test logs, state captures and installation hashes. Stage installation under that directory with DESTDIR, preserve the previous installed executable, and atomically replace only `~/.local/libexec/winixexplorer`. Its hash matches the staged executable and installed `--version` succeeds. Existing windows remain open and must be reopened to load the correction. No plugin, Debian package or public release was rebuilt. No commit revision exists yet.

## 2026-11-24 11:02 — Refine the Navigation pane, add section collapse and retire Folders

**Request and behavior:** implement the six approved Navigation pane decisions: increase the item leading margin by four logical pixels (16 to 20); make section headings slightly brighter than the ordinary items while slightly dimming the items; use the same font and size for both; outdent section labels by eight pixels relative to their previous position after applying the new item margin; make every present section collapsible with an open two-stroke chevron; completely remove the separate Folders tree pane and its presentation controls. The user explicitly selected immediate implementation for all six decisions. Existing desktop windows are left open and load the new implementation when reopened.

**Layout and colors:** add the canonical `changes/additions/src/panels/places/sidebarlayout.h` constants `ItemLeadingMargin=20` and `GroupOutdent=8`. `PlacesPanel::PlacesPanel()` reserves 12 pixels outside the viewport and the delegate reserves another 8 inside each item, giving the requested 20-pixel leading inset while retaining enough viewport area to draw the outdented labels without clipping the first glyph. The original extra 4-pixel icon padding remains. `KFilePlacesViewDelegate::paint()` uses the same `option.font` for headings and items and includes the body inset in text/icon geometry; `drawSectionHeader()` keeps its original leading six-pixel label padding inside the outdented viewport and draws the chevron at the trailing edge. Expanded chevrons point down; collapsed chevrons point inward, mirrored in RTL. `explorer-experience/colors/dark-tokens.json` supplies `sidebar.groupText=#eeeeee` and `sidebar.text=#e2e2e2`. Native System mode uses the normal palette text for headings and a four-percent mix toward the background for ordinary items. Native selected-item text remains governed by HighlightedText.

**Section state and input:** add `KFilePlacesView::isGroupCollapsed()` and `setGroupCollapsed()`. Store stable numeric group IDs under `[WinixExplorer Sidebar]/CollapsedGroups` in the application's own config. `updateHiddenRows()` retains the first otherwise-eligible row as a heading-only carrier and hides the group's other rows without changing bookmarks or group-hidden flags. Size hints and painting omit the carrier's bookmark body. Recompute carriers after removal, insertion, filtering/layout changes, visibility data changes and URL changes. Header left-click/tap toggles the section; middle-click does not activate the carrier bookmark. Keyboard leading/trailing arrows collapse/expand, with RTL reversal, and Enter/Space expands a focused collapsed heading. Preserve keyboard focus on the retained heading when collapsing the selected group. Header hit areas cannot eject a device, start a bookmark drag, receive a transfer or trigger delayed URL activation. Section hide/show remains independent from collapse, so a hidden section has no heading until explicitly shown again.

**Removed Folders routes:** remove Folders construction, signals, dock action and F7 binding from `src/winixexplorermainwindow.cpp`; remove `isFoldersPanelEnabled()` and its feedback field; omit the folder-panel sources/headers/settings generator from the host build; remove the background-double-click action choice. With no dock object or action, saved layouts cannot restore it and toolbar/shortcut configuration cannot expose it. `ribbon/src/ribbonpages.cpp::addNavigationPaneActions()` now binds Navigation pane directly to Places and no longer adds Show Folders. Update Ribbon documentation and the maintained Markdown command review: C6/C7 are unavailable after removing their panel, and the dock context menu no longer lists Folders. The protected historical Word document was not accessed. Existing KDE source files for the retired pane remain unbuilt for source provenance.

**Regression coverage and observed results:** add canonical `sidebarlayouttest.cpp` and register it in the host tests. Final isolated results: Sidebar **7/7 QtTest results** (LTR/RTL pointer and keyboard collapse, no carrier activation, persisted state, insertion/URL/hide/show updates, actual rendered heading/item colors, gutter geometry, no Folders action/F7/dock even after legacy layout restoration); Ribbon `navigationPaneVisibility viewAndSearch` **4/4**; `interfacecolorstest` **3/3** across its Dark and native System scenarios, with private captures visually inspected; Experience color runtime **14/14**. Host, Ribbon and Experience builds pass. Tests use short disposable paths, a private session bus with no service activation and an unavailable private system-bus address, avoiding desktop daemon/hardware changes. An initial test harness used overly long runtime socket paths and was corrected before the passing runs. Public-source checks report no errors. No complete suite pass is claimed.

**Additional checks and limits:** the broader existing Ribbon `independentGrouping` test fails after switching folders because groupRole becomes empty instead of retaining modificationtime. It reproduces both in a fresh profile and using the previously installed private library; no main-file-view grouping code was changed here. The optional Preview switching suite reaches its docking controls but cannot render the sample with this restricted private bus/user-manager environment; it was stopped after its text-rendering assertions failed, and its exact isolated children were terminated. These wider failures are retained in the evidence and do not replace the passing focused Navigation tests. Normal real-session Preview rendering was not revalidated. No Debian package or public release was produced.

**Delivery and reproduction:** synchronize canonical additions and regenerate `changes/patches/winixexplorer-host.patch.xz` with `python3 tools/update-host-patch.py`. Use `python3 tools/reconstruct-host.py --output work/qa-navigation-pane-20261124/reconstructed-source` to verify reconstruction. The existing local build is rebuilt with `cmake --build work/build-host --parallel 4`; separately rebuild and stage Ribbon and Explorer Experience. Stage the host via DESTDIR first, then atomically replace only `~/.local/libexec/winixexplorer` and `~/.local/lib/winixexplorer/libwinixexplorerprivate.so.25.04.3`. Keep the original wrapper, tabs and desktop profile. The normal launcher already loads the updated staged Ribbon and Experience plugins. Installation hashes and before-copies are in ignored `work/qa-navigation-pane-20261124/installation.json` and `installed-before/`. Installed `--version` succeeds and its RUNPATH resolves only the user-local host libraries. Detailed logs, restricted test runner, source before-copies, rebuilt test executable, rendered captures and reconstruction evidence are retained under that task directory. Reconstruction succeeds and all 12 affected/relevant reconstructed source files match the effective build source byte-for-byte; the compressed historical host patch still emits whitespace warnings during application. Final public-source and Git whitespace checks pass. No commit revision exists for this work.

## 2026-11-23 19:06 — Add a leading inset to the Search Ribbon

Time zone: Africa/Tunis (24-hour time).

**Reason and behavior:** add the requested empty space before the first Search command, whose checked button background previously started close to the command-area edge. `RibbonPage::rebuild()` in `ribbon/src/ribbonpage.cpp` applies an eight-logical-pixel leading contents margin to Search, mirrored to the right in RTL. It resets that margin to zero on the other pages, preserving their existing group spacing. The inset applies to the complete Search page and participates in its ordinary sizing/overflow calculation. No host code, search behavior, defaults or action ordering changed.

**Checks and delivery:** the Ribbon build passes. Reuse the existing frozen integration executable with the newly staged plugin and select `viewAndSearch searchVisualLayout`: both Ribbon startup combinations, with/without Preview, pass **9/9 QtTest results**; both classic combinations pass setup/cleanup and explicitly skip the seven Ribbon-specific cases. Native Wayland layout checks pass **8/8 results** across light/dark, RTL and indexing-availability combinations. Inspect native command-row captures to confirm the leading gap and mirrored placement; existing narrow-area/widening checks pass. Back up and atomically replace only the development launcher's staged Ribbon module; installed bytes match the tested copy. Existing windows must be closed/reopened to load it. No host installation or Debian archive was rebuilt. Private before-copies, build/staging/test logs, native captures and the installation digest are under ignored `work/qa-search-ribbon-inset-20261123`. No commit revision exists yet. Final public-source and whitespace results are retained with this evidence.

## 2026-11-23 18:54 — Expose all native search filters as Ribbon dropdowns

Time zone: Africa/Tunis (24-hour time).

**Reason and behavior:** the native Type, Date, Rating and Tags filters were easy to miss because the previous Refine group disappeared outside indexed locations and used compact selectors. Present all four as large, two-line Ribbon dropdowns with 24-pixel icons, matching the other Search commands. Keep the original type/date/rating choices and tag menu, matching values, selection/clearing and saved-search restoration. Checked buttons and captions reflect active filters; Tags shows the selected count with the native tag names in its accessible name and tooltip. Refine stays visible in the Ribbon. Unsupported locations disable the controls and explain that file indexing is required; the search backend is not bypassed. Tags also retains its native availability rule. The classic search bar retains its original combo boxes and tag presentation.

**Implementation and porting:** `WinixExplorerFacetsWidget` in the effective host's `src/search/winixexplorerfacetswidget.{cpp,h}` accepts the optional Ribbon presentation flag. `ribbonSelector()` builds the dropdown choices directly from each original QComboBox's items and sends the original `activated` signal after changing the original selection. `currentIndexChanged` synchronizes captions, menu checks and active-button state, including restoration from search URLs. The native hidden selectors remain the source of filter values; query generation is unchanged. `updateTagsSelector()` adds only the Ribbon caption/count/checked presentation while preserving the existing tag actions and Clear Selection handler. `WinixExplorerSearchBox::init()` passes the presentation flag, replaces its previous two-row filter layout with the four large controls and applies the existing Ribbon size/menu properties. `updateFacetsVisible()` keeps the Ribbon group visible with correct enabled state and a useful unavailable tooltip; the classic visibility condition is unchanged. Add original GPL-2.0-or-later rating/tag SVGs in light/dark variants under `ribbon/assets/icons/` and register them in `ribbon.qrc`. Regenerate `changes/patches/winixexplorer-host.patch.xz` and update `ribbon/README.md`. No dependencies or host/plugin interface version change is required.

**Checks and observed results:** full host and Ribbon builds pass. The isolated `winixexplorersearchboxtest` passes **15/15 QtTest results**. New classic/Ribbon parity cases activate the real menu actions and verify identical Image, Today and three-star native query values, filename and folder scope, tags containing spaces, removal of a selected tag, restoring all four filters from a search URL, and resetting to Any values. The existing combined-search fixtures also pass. Initial parity-test diagnostics were corrected to inspect the detached QWidgetAction widget and populate the tag menu through its normal about-to-show path; those earlier failures remain in the evidence and are not counted as passes.

The selected Ribbon checks (`viewAndSearch searchVisualLayout contextualTabsCustomization customizationUpgradesOldLayouts`) pass **13/13 results** with Ribbon alone and with Preview. Both classic startup combinations pass setup/cleanup and explicitly skip the 11 Ribbon-specific cases. The six visual rows cover light/dark and RTL, with/without indexing, all four visible dropdowns, icons, popup/check state, disabled explanations, narrow-area overflow and widening. Native Wayland verification passes **8/8 results**; command-row captures were visually inspected in light, dark, RTL and unavailable states. The preserved native queries are verified without claiming a new real-index result matrix for each metadata criterion.

**Delivery and limits:** a fresh reconstruction matches all **942 effective source files**. Stage the host with the WinixExplorer CMake component and `DESTDIR`; back up and atomically replace only the development launcher's Ribbon module and executable. Installed hashes match the tested stage, and the installed executable loads and reports version 25.04.3. Existing windows remain open and must be closed/reopened to load the change. Personal indexing settings and running searches were not rewritten. The earlier Debian archive was not rebuilt and this is not a full application-suite certification. Private backups, build/test logs, the frozen integration source/binary, native captures, reconstruction receipt and installed hashes are under ignored `work/qa-search-filters-20261123`. No commit revision exists yet. Final source-publication and whitespace checks are recorded with this evidence.

## 2026-11-23 18:43 — Make native search the primary Search Ribbon

Time zone: Africa/Tunis (24-hour time).

**Reason and behavior:** hide the unsupported Windows-style left section of Search Tools and defer its implementation to version 0.2.0 in `TODO`. The working native search controls now form the primary command area. Search in and Location use large buttons with 24-pixel icons above their labels; Options provides the existing KFind launcher when installed, Save Search and Close Search. Refine retains the native indexed filters in a two-row grid and is shown only where indexing supports them. Group captions, spacing, hover/checked states and icon artwork follow the other Ribbon pages. From Here keeps a short caption and the complete location in its existing tooltip. Search matching, target selection, scope, saved-search behavior and the classic toolbar workflow are preserved.

**Implementation and porting:** `WinixExplorerSearchBox::init()` in the effective host's `src/search/winixexplorersearchbox.cpp` builds the grouped Ribbon layout around the existing controls and signal connections; its classic branch retains the compact scrolling row. `setSearchPath()` selects the short Ribbon caption, and `updateFacetsVisible()` also hides/shows the Refine frame and its caption. Filter controls reserve their natural width plus padding. Regenerate `changes/patches/winixexplorer-host.patch.xz` with `tools/update-host-patch.py`. In `ribbon/src/ribbonpage.cpp`, keep the search widget owned by its original QWidgetAction, apply the bundled icons and let each complete native control overflow independently, so narrow command areas retain the first controls. Page direction follows the interface. `ribbonpages.cpp` registers deferred placeholder IDs as invisible, including references in saved layouts. Remove their default entries from `assets/ribbonui.rc` and remove `upgradeSearchLayout()` from `ribbonwindow.cpp`; old layouts no longer have placeholders inserted. The XMLGUI version stays 5 and existing native-marker placement and other customization are retained. Update `ribbon/README.md` and the existing integration tests. No new artwork or host interface revision is required.

**Checks and observed results:** the complete host and Ribbon builds pass. The isolated host search suite passes **13/13 QtTest results**, including single/combined targets, old preferences, URL restoration and real combined-search fixtures. The selected Ribbon checks (`viewAndSearch searchVisualLayout contextualTabsCustomization customizationUpgradesOldLayouts`) pass in both Ribbon startup combinations, with and without Preview: **13 passed, 0 failed, 0 skipped** each. The two classic startup combinations pass setup/cleanup and explicitly skip the 11 Ribbon-specific cases. Coverage includes search submission/results, combined filename/content, scope changes and closing search; light/dark and LTR/RTL layouts with and without indexed filters; large icons, complete control bounds, narrow command viewports and widening; native QWidgetAction reuse; and saved XMLGUI versions 3/4/5 with hidden placeholder IDs. Native Wayland layout verification passes **8/8 results** across the six appearance/indexing combinations. Indexed-filter availability uses a real disposable Baloo configuration; tests restore it afterwards and wait for queued layouts. Native command-row captures are retained privately and visually inspected. Earlier failed diagnostics and test-harness corrections remain in the evidence directory and are not counted as passes.

**Reconstruction, installation and limits:** a fresh reconstruction matches all **942 effective source files**. Stage the host with `DESTDIR` and the WinixExplorer CMake component; back up and atomically install the tested executable for the existing development launcher. The installed executable and staged Ribbon module match their tested hashes; the installed executable loads and reports version 25.04.3. Existing windows stay open and must all be closed/reopened to load the new executable and module. Personal profiles are not rewritten. This is a focused search/layout verification, not a full application-suite or rebuilt Debian-package result. Build logs, frozen integration-test source/binary, private offscreen/native captures, backups, reconstruction comparison and installation hashes are under ignored `work/qa-search-ribbon-20261123`. No commit revision exists yet. `python3 -B tools/check-public-source.py` passes with no errors and `git diff --check` passes for the changed code, documentation and TODO.

## 2026-11-23 18:40 — Defer unfinished contextual Ribbon tabs to V2

Time zone: Africa/Tunis (24-hour time).

**Reason and behavior:** the 12 unfinished contextual tabs previously appeared with empty command areas and were offered in Configure Toolbars. Disable their context-driven appearance and exclude them from Settings > Configure Toolbars for both fresh and previously customized profiles. Computer and Search Tools remain available, as do the four main tabs, Navigation and user-created tabs. The complete deferred list is Network, Recycle Bin Tools, Drive Tools, Picture Tools, Music Tools, Video Tools, Compressed Folder Tools, Disc Image Tools, Shortcut Tools, Application Tools, Library Tools and HomeGroup.

**Implementation and porting:** add `ContextTab::enabled` in `ribbon/src/ribboncontext.h`; retain all names, IDs and context conditions in `ribboncontext.cpp`, mark the 12 unfinished definitions disabled, and gate `contextualTabs()` on this flag. In `ribboncustomization.cpp`, `hideDeferredContextToolbars()` applies KDE's `noEdit=true` to those toolbars in both the default and current XMLGUI drafts before the standard editor loads them. This also hides old saved entries without discarding their action lists. Apply retains those hidden lists; the personal profile is not rewritten during installation. No layout-version bump or host-interface change is needed. `TODO` lists every tab under V2 / 0.2.0 and explicitly requires implementing its tools, re-enabling its contextual appearance and restoring it to Settings > Configure Toolbars. Update `ribbon/README.md` and the existing integration regressions accordingly.

**Checks and observed results:** `cmake --build work/build-ribbon --parallel 4` passes. Stage the module with `cmake --install work/build-ribbon --prefix "$PWD/work/qa-deferred-context-tabs-20261123/stage" --component Ribbon`. Run `WINIXEXPLORER_TEST_THISPC_PLUGINS="$PWD/work/install-this-pc/plugins" WINIX_RIBBON_TEST_FILTER='homeAndContext contextualTabsCustomization customizationUpgradesOldLayouts viewAndSearch computerCommands computerCustomization configureToolbarsPersistsChanges customTabManagement' dbus-run-session -- bash ribbon/tests/run-integration.sh work/build-host work/qa-deferred-context-tabs-20261123/stage/plugins`. The Ribbon run passes **10 selected cases plus setup/cleanup: 12 passed, 0 failed, 0 skipped**. Coverage includes all 12 absent chooser entries, image-selection suppression, XMLGUI versions 3/4/5, retention of an action stored in an older hidden Picture toolbar, Apply/reopen, native search controls, Computer commands/customization and custom-tab management. The classic run passes setup/cleanup and explicitly skips the 10 Ribbon-specific cases. An initial regression-test compile referenced a later helper before declaration; the redundant assertion was removed and the final run passes. `git diff --check` passes for the changed files. `python3 -B tools/check-public-source.py` passes with no errors and is repeated after this log entry.

**Installation and limits:** `cmake --install work/build-ribbon --component Ribbon` installs the tested module to the development launcher's staged plugin directory; its bytes match the isolated tested copy. Existing application windows still have their previously loaded module and need to be reopened. No running window was closed and no Debian archive was rebuilt. Native interactive display behavior was not separately verified; the selected integration checks used disposable offscreen profiles. Private before-copies, build/install logs and exact test results are under ignored `work/qa-deferred-context-tabs-20261123`. No commit revision exists yet.

## 2026-11-23 18:14 — Restore exclusive side panes and remove Switch dock tabs

Time zone: Africa/Tunis (24-hour time).

**Reason and behavior:** correct the three regressions reported after adding the Preview/Details Switch button: both Ribbon pane commands could remain checked, a Quick Preview / Information tab bar appeared below the pane, and hiding a focused Switch moved focus to the Navigation pane button. Opening either pane now closes the other, including after repeated Switch operations and when restoring an affected saved layout. Switch replaces the pane without creating dock tabs and returns focus to the active file view.

**Implementation and porting:** in the reconstructed host's `src/winixexplorermainwindow.cpp`, `WinixExplorerMainWindow::switchSidePanel` moves focus before hiding the source, detaches the target and uses `splitDockWidget` instead of `tabifyDockWidget`; it retains the existing dock size/area and floating-window geometry paths. In canonical `changes/additions/src/plugins/ribbonhost.cpp` and its generated mirror, `makePanesMutuallyExclusive` observes both native dock action `toggled` signals and dock visibility. It explicitly detaches/re-adds the hidden counterpart: Qt can omit hidden members from `tabifiedDockWidgets` while retaining the old visible tab bar. A queued normalization also repairs layouts saved with both panes closed. Ordinary action states continue to drive the Ribbon and shortcuts, and keyboard focus styling remains available for actual keyboard navigation. Regenerated `changes/patches/winixexplorer-host.patch.xz` from the current effective source without resetting other work.

**Regression checks and observed results:** the original implementation fails the added tab-bar regression. `cmake --build work/build-host --parallel 4` passes after the repair. `python3 -B tools/run-audit-checks.py --component host --host-plugins all --filter '^paneswitchtest$' --output work/qa-pane-switch-fix-20261123/offscreen-verified` passes all **7 QtTest results**, covering Dark/System and LTR/RTL, repeated clicks, mutually exclusive Ribbon commands and F8/F11 after Switch, retained selection, pane width/location, moved/narrow panes, folders and unsupported files. The native Wayland run using `winixpreview/integrations/winixexplorer/tests/run-pane-switch.py`, the staged Preview/Experience/Ribbon plugins and `--platform wayland` also passes **7/7**, with screenshots inspected for both panes and appearance modes. The focus assertion checks the window's retained focus target because Wayland may decline compositor activation; native shortcut delivery is conditional on activation, while the offscreen run covers it unconditionally. An initial native run exposed this test-harness activation assumption; the corrected assertion still requires focus to remain inside the file view.

`WINIX_RIBBON_TEST_FILTER=previewAndDetailsPanes dbus-run-session -- bash ribbon/tests/run-integration.sh work/build-host work/install-ribbon/plugins work/install-winixpreview-plugin/plugins` passes all **four plugin combinations**. Its enhanced legacy-layout cases verify exclusive action states and that the actual native dock tab bar is hidden, for separate/tabbed layouts saved open/closed. An intermediate check found that action-state assertions alone missed the stale tab bar; the final code passes the stricter visible-widget check. Fresh reconstruction with `python3 -B tools/reconstruct-host.py --output work/qa-pane-switch-fix-20261123/reconstructed-final` matches all **942 effective source files**. `python3 -B tools/check-public-source.py` passes with no errors; `git diff --check` also passes for the changed code, tests and log.

**Installation and scope:** staged the final host with CMake, backed up the existing local executable/private library, then atomically installed those two files for the existing development launcher. Installed hashes match the staged files. The existing running application was left open; all its windows must be closed and the application reopened to load the correction. Personal settings were not rewritten; affected layouts repair themselves when loaded. The previously built Debian package was not rebuilt. Private before/after sources, build/test logs, native screenshots, reconstruction comparison and installation hashes/backups are retained under ignored `work/qa-pane-switch-fix-20261123`. No commit revision exists yet.

## 2026-11-23 18:10 — Restore Recycle Bin naming under a C/POSIX launch locale

Time zone: Africa/Tunis (24-hour time).

**Reason and observed trigger:** an existing desktop window displayed `Trash` in Places despite the previous Recycle Bin catalog changes. Its real environment was `LANG=C.UTF-8`, `LC_ALL=C.UTF-8`, `LANGUAGE=en_GB:en`. Reproducing that combination failed the native framework-label and host-caption assertions: gettext suppresses translation catalogs under the C/POSIX message locale. Merely selecting KI18n languages does not bypass that gettext behavior.

**Implementation and porting:** `changes/additions/src/trash/recyclebintranslations.{cpp,h}` opts into a Qt startup hook when Explorer calls `initializeTranslations()`. After Qt initializes the C locale, the hook activates an installed message locale from the explicit `LANGUAGE` preference only when the current message category is C/POSIX. Only process-local `LC_MESSAGES` changes; numeric/date locale categories, locale environment variables and child-process settings are preserved. Shared KDE catalogs and saved bookmark names are not rewritten. Existing private British English catalogs then supply the uniform Recycle Bin wording to Places, captions, breadcrumbs, commands, settings and native confirmations. Native fallback remains if no requested message locale is installed. Other programs linking the code without explicit initialization do not opt in.

**Regression coverage:** extend `recyclebintranslationtest.cpp` to inspect the actual Places display text and original-label role, retain the system bookmark's stored `Trash` title, preserve an unrelated user bookmark label, and verify unchanged locale environment and numeric/date categories. Register `recyclebintranslationcposixtest` in the host's `src/tests/CMakeLists.txt`; update `tools/run-audit-checks.py` to retain its C.UTF-8/explicit-language environment. The canonical additions and effective source are synchronized, and the consolidated host patch is regenerated. No Context Menu command layout changed.

**Observed verification:** the isolated all-plugin runner passes both registered suites, **27/27 cases each**, under ordinary British English and the failing C.UTF-8 launch configuration. The same frozen test executable passes **27/27 cases on native Wayland**, loading the installed host libraries. Checks cover catalog byte orders, framework messages/plurals, real Places/captions/breadcrumb/settings, 15 command contexts, literal user filenames, a cancelled native confirmation and preserved Arabic localization. Native window and confirmation captures are retained privately. The host catalog scan finds no remaining old English display wording; the technical `application/x-trash` MIME identifier remains intact. The independently maintained Desktop command/shortcut labels already use Recycle Bin. Source publication and reconstruction receipts are recorded with the task evidence.

**Installation and scope:** atomically install only the tested Explorer executable with its existing portable runtime library path; do not replace the installed shared library or companion plugins. Launch a new desktop window with the original C.UTF-8 environment and verify its live D-Bus action reads `Move to Recycle Bin`; the old process still reads `Move to Trash` until reopened. Existing windows are preserved. The prior Debian archive was not rebuilt, and this is not a full application-suite or release certification. Evidence, prior artifacts, intermediate failures, final tests, installation hashes and the live-window receipt are under ignored `work/qa-recycle-bin-20261123/`. No commit revision is available.

## 2026-11-23 18:03 — Set the requested defaults for new installations

Time zone: Africa/Tunis (24-hour time).

**Reason and behavior:** make a fresh Winix Explorer profile start with item checkboxes disabled, restore folders/tabs/window state from the previous session, leave Information Panel “Show item on hover” disabled, and remember display style separately for each folder. These are schema defaults, so explicit user preferences continue to take precedence; no installer-time profile rewrite or migration was added. With no saved session, the existing startup-location fallback still applies.

**Implementation and porting:** in the reconstructed host's `src/settings/winixexplorer_generalsettings.kcfg`, set `General/ShowSelectionToggle=false`, `General/RememberOpenedTabs=true` and `General/GlobalViewProps=false`. In `src/panels/information/winixexplorer_informationpanelsettings.kcfg`, set `InformationPanel/showHovered=false`. Regenerate `changes/patches/winixexplorer-host.patch.xz` with `python3 -B tools/update-host-patch.py`; its decompressed difference contains only these four defaults and their two file-index hashes. `RibbonHost::addViewActions`, `FoldersTabsSettingsPage::loadSettings`, `PanelSettingsPage::loadSettings` and `GeneralViewSettingsPage::loadSettings` already read these settings, including their Restore Defaults paths. No changes to those consumers were required. Document the first-profile behavior in `docs/packaging.md`.

**Reproducible checks and observed results:** `cmake --build work/build-host --parallel 4` passes. Fresh reconstruction with `python3 -B tools/reconstruct-host.py --output work/qa-install-defaults-20261123/reconstructed-host` matches all **942 effective files**, excluding Quilt/Git/cache bookkeeping. `python3 -B tools/run-audit-checks.py --component host --host-plugins all --filter '^(viewpropertiestest|sortdirectiontest|iconselectionsettingstest)$' --output work/qa-install-defaults-20261123/related-tests` passes **3/3 suites**. The same isolated runner with `--filter '^winixexplorermainwindowtest$' --test-argument testAutoSaveSession --output work/qa-install-defaults-20261123/session-test` passes the selected session-save case; this is not a full main-window-suite result. A local native offscreen probe, linked against the rebuilt host libraries, verifies all four generated settings, the matching settings-page controls and Ribbon checkbox in a fresh profile, then writes the opposite preferences and verifies they survive a process restart. Restore Defaults displays the four requested defaults even with those saved overrides. All three probe processes pass. The source-publication checker passes with no errors; repeat `python3 -B tools/check-public-source.py` after documentation edits.

**Scope and evidence:** private backups, the exact patch difference, probe source/build/run logs, reconstruction comparison and isolated test results are under ignored `work/qa-install-defaults-20261123`. No personal profile, live installation or already-built Debian archive was changed. Interactive Plasma and a newly built package were not verified in this change. No commit revision exists yet.

## 2026-11-23 16:44 — Implement complete Debian packaging

Time zone: Africa/Tunis (24-hour time).

**Reason and implementation:** provide one installable Debian 13 amd64 package containing the host and all five Explorer addons, while keeping Winix Copy and Winix Desktop independent. `tools/build-debian-package.py` configures and stages seven projects with `DESTDIR`, private runtime libraries/plugins, full Preview backends and fixed system-helper paths. `tools/debian_package.py` removes development SDK files, validates architecture, symlinks, permissions and RPATH, retains static dependency notices and calculates ELF/runtime dependencies. `tools/check-debian-install.py` checks executable startup, shared-library resolution and addon loading in a disposable profile. Seven payload regression tests cover this implementation. Preview's generated Office wrapper declares its GPL-3.0-or-later license in Cargo metadata. All package installation checks use disposable filesystems without changing workstation defaults.

## 2026-11-23 16:07 — Prepare the source repository for public review

Time zone: Africa/Tunis (24-hour time).

**Reason and scope:** make the source buildable and reviewable outside the original workstation, separate personal development evidence from public files, and keep future product screenshots subject to an independent privacy review. No GitHub repository, remote upload, initial commit or live application/helper installation was performed. The existing local application was not restarted.

**Build and tools:** `tools/source-inputs.json` and `reconstruct-host.py` provide explicit HTTPS downloads with pinned SHA-256 verification, a size bound, complete-response checking, bounded retries, atomic cache publication and mismatch/existing-output refusal. A fresh run exposed a truncated streamed response; verification rejected it and the completed-response path now passes. `debian-build-dependencies.txt` and `install-build-deps.sh` share the Debian 13 requirements with CI. `build.py` coordinates independent builds/staging, uses the real system helper path for This PC without installing helpers, and sets the Preview adapter's staged-library RPATH. `bootstrap-rust.py` installs the checksum-pinned official Rust 1.91.1 components locally. `install-system-helpers.py` now plans portable source paths and hashes and applies only the two named, verified helpers; staging requires no privilege and targets/sources reject symlinks. Legacy helper deletion is no longer implicit. Open With, pane-switch and identity migration tools resolve user/project paths dynamically.

**Test isolation:** `run-audit-checks.py` respects relocated build/stage paths, supplies private application-menu fixtures and an explicit Breeze theme, and invokes FUSE cleanup only for an actual mount. Its profile context preserves a still-mounted directory rather than recursively deleting through it. This PC's two self-profiling menu tests use `tests/testprofile.h` to prepare their own KService menu. Fresh headless checks initially lacked that desktop menu and the KDE icon platform integration; the actual assertions remain unchanged and now pass with documented dependencies/fixtures. The geometry diagnostic showed an empty icon rectangle caused by an unloaded theme; no production geometry change was needed. A workstation-specific test volume label became the neutral `Data` fixture. The report generator writes into ignored `work/menu-review` by default. All maintained command-table rows and their order match the pre-preparation version; no menu behavior changed.

**Publication and privacy:** `.gitignore` excludes builds, profiles, captured evidence, local reports and archived artwork. `public_source.py`, `check-public-source.py` and `prepare-public-source.py` inventory exactly the proposed source, reject private paths/media/symlinks, check credential patterns and Markdown file/heading links, require reviewed digests for raster icons/empty templates/embedded SVG images and binary host-patch sections, and export a checked source tree with a content manifest and normalized archive metadata. The protected historical Word artifact is excluded by name and was not opened, rendered, hashed, verified, modified or deleted. Existing captures are kept privately. No product screenshots were added.

**Licenses and documentation:** the root license, component license map, contribution/security guidance, issue/PR templates, build/test/package/release/privacy guides and README describe the supported source layout and development status. Fixed the incorrect upstream name in Debian copyright metadata. Verified the active application SVG byte-for-byte against the pinned Win11 theme; preserved its declared GPL-3 artwork notices. Replaced three unverified mobile-device imports with attributed upstream alternatives and retained the prior files privately. Removed a nonfunctional editor export path from an attributed SVG. Rendered/reviewed the 14 interface SVGs containing raster pieces. All 348 binary patch sections were checked: forward images match pinned upstream/canonical artwork and deleted paths belong to the verified upstream. Original KDE manual images retain their provenance. The obsolete upstream-project homepage is no longer presented as this project's homepage; set the actual repository URL after publication.

**Observed verification:** all seven component builds pass in a fresh Debian 13 package filesystem under an unprivileged namespace, without the original local development prefix or desktop session. Publication/tool regressions pass **11/11**. The selected CI matrix passes **17/17 CTest suites**: This PC **6**, Experience **4**, host **5**, Preview protocol/settings **2**. All **8** Open With association/real-fixture-launch scenarios pass. A fresh host reconstruction matches **941/941 effective files**, with no differences. Python syntax and declared shell interpreters parse; the GitHub workflow passes actionlint **1.7.12**. The host Debian package builds, its metadata/contents are inspected, its extracted executable reports its version, and the host/Preview-adapter shared-library resolution has no missing dependencies. Package instructions build all host targets before CMake installation. The final publication check and source export are repeated after these documentation updates. Earlier failed/stopped diagnostics remain in private receipts and are not relabeled as passes.

**Practical limits:** these are local source-publication checks, not a hosted GitHub CI result or a stable binary release. The host matrix is the five selected suites. Full sandboxed Preview runtime, native display, live SMB/SFTP/storage fixtures and clean desktop package install/upgrade/removal still require their documented release verification. Private vulnerability reporting, the public contact policy and the actual homepage URL must be configured on the eventual repository. The [dated machine-readable summary](validation/2026-11-23-source-preparation.json) records exact scope and dependency versions. No commit revision exists yet.


## 2026-11-28 14:01:29 Africa/Tunis — 0.1.0 Beta release preparation (incomplete)

Reason: apply the founder-approved first public 0.1.0 Beta identity, final English descriptions and actual source/issue URLs. The canonical AppStream metadata was updated with the approved UI/UX wording, two product paragraphs, JokanderX contact, GitHub URLs and the development release channel dated 2026-11-28. A source baseline archive and manifest were saved before edits. The existing package archives were moved into the desktop backapp directory with their original locations and SHA-256 values recorded. The later transactional package-builder/copy-settings edit script stopped before writing any files because its Desktop RPM root-line anchor did not match. No new release build, runtime validation or public-source validation has run yet. Required follow-up: inspect and correct that script anchor, finish the builders and public command integration, then run the maintained release workflow and full target checks.
Affected files so far: changes/additions/packaging/debian/org.winix.Explorer.metainfo.xml and this log.

Local preparation/error receipt: stopped-error.json in the private release-preparation workspace
Commit: none.


## 2026-11-28 14:15:58 Africa/Tunis — Resume 0.1.0 Beta release preparation

Resolved the whitespace-sensitive transactional editor mismatch and resumed ordinary error handling as clarified by the founder. The product metadata, canonical descriptions, contact and GitHub URLs are updated. Both native package builders read the same product text; the Beta encodings are 0.1.0~beta for DEB and 0.1.0-0.1.beta for RPM. Public command changes preserve private configuration/log/D-Bus identities. Desktop native adapters and changed Copy capture components require new matching builds.

Checks observed before the release snapshot: all three AppStream files passed appstreamcli validation; 126 Python source files parsed successfully. Explorer tool regressions ran 97 cases, with two archive tests initially blocked by pre-existing private cleanup paths in the development log. Those paths were removed without weakening the publication validator; the seven Fedora packaging tests and checked public-source inventory then passed. Historical development release headings were normalized (for example 0.3.1 to 0.0.31) while actual archived binary names/hashes were preserved. Full native, installed-package, sandbox and lifecycle certification remains required and is recorded with the matching release artifacts. No commit has been made.


## 2026-11-28 14:57:09 Africa/Tunis — Refresh the first public Beta release snapshot

Reason: concurrent founder-reviewed documentation and GitHub preparation changed checked publication inputs after the first release snapshot. The disposable workflow was interrupted during runtime provisioning and is resumed with its supported --refresh-source option. Existing receipts remain historical, source/check results are invalidated, and the unchanged build SDK may be retained according to the workflow policy. No prior validation is assigned to changed bytes.

Also corrected packaging/fedora/winix-explorer.spec.in so its generated current changelog entry uses the canonical RPM release substitution (0.1.beta for this Beta) and the same full maintainer/contact field as the package header. Product code and private data identities are unchanged. The metadata/template and publication checks are rerun before freezing the refreshed sources; complete package/native/sandbox/runtime results are recorded with the exact release artifacts. Commit: none.


## 2026-11-28 15:26:06 Africa/Tunis — Final installed identity and packaging corrections

Completed the reconstructed host About identity with founder contact abrt2551@gmail.com, the approved Winix organization homepage and the actual winix-explorer issue URL, retaining every upstream author and notice. Regenerated changes/patches/winixexplorer-host.patch.xz with tools/update-host-patch.py from the pinned reconstructed source rather than editing only a build mirror. tools/installed_runtime.py now checks the founder email alongside the founder/upstream authors. RPM description rendering wraps canonical paragraphs at 78 columns without changing text. The disposable DEB workflow was interrupted during compilation and is resumed with its supported source refresh; its existing compatible native compilation cache is retained, while checks are rerun for these exact inputs. Current source/publication checks and final package results accompany the matching artifacts.

Scope: ordinary release implementation/test corrections authorized by the founder. No host application installation, public upload, desktop default change or end-user compilation was introduced. Previous failed receipts are retained. Commit: none.


## 2026-11-28 19:28:17 Africa/Tunis — First public Beta rebuild and final installed validation

Reason: complete the founder-authorized 0.1.0 Beta rebuild with the canonical winix-explorer package/launch command, approved English descriptions, JokanderX contact, organization homepage and real project source/issue URLs. Canonical metadata and release/packaging tools generate Debian 0.1.0~beta and RPM 0.1.0-0.1.beta from product 0.1.0 with the Beta channel. The maintained host patch adds founder contact/homepage/bug-report information to src/main.cpp KAboutData while preserving all upstream author and copyright credits. Historical development headings were normalized independently of the immutable names/hashes of previous binary artifacts. No new desktop defaults were enabled.

The official DEB used the maintained tools/release.py workflow from a sealed checked source export, including reconstruction of the final host patch, a complete cold application/Preview build and all 19 required release checks. The resulting report is ready_for_release=true. The Fedora 41 baseline RPM build completed the full application/Preview build and 31 native source-test groups. Checked source inputs, archive checksums, corresponding source/SRPM, recipes, environment inventories and original build output accompany the local installers. A sealed export avoided unrelated concurrent founder-reviewed documentation edits changing the active build fingerprint; later completion notes do not alter the archived compiled inputs.

Observed final-file compatibility: the identical DEB passed on Debian 13 and Ubuntu 25.04/25.10/26.04/26.10; the identical RPM passed on Fedora 41/42/43/44/45. Each state passed canonical product metadata, installed startup and owned-payload verification, real GUI copy/rename/cut/move/delete, all 40 Preview integration cases with zero skips, actual native Wayland startup, PackageKit wire inspection and four hash-verified codec fixtures. Fedora additionally passed the live sandbox/root probe with SELinux Enforcing. Reinstall/remove tests preserve stock Dolphin files and synthetic user preferences; Debian purge removes the package-owned system profile while retaining user data. Each runtime and lifecycle report is bound to the final installer SHA256.

Ordinary private QA corrections: declare the independent official FFmpeg command as a fixture generator after production install/GUI checks, then create one setup fixture before the unchanged original video-test deadlines. The first missing-generator run was rejected for four skipped cases. Under simultaneous fresh package provisioning, one Ubuntu 25.04 help check and one Fedora 43 Word Preview check exceeded their unchanged wall budgets; original failures were retained, and complete checks passed on identical installers with task provisioning I/O deprioritized. Actual application checks use normal I/O priority. No application timeout, sandbox rule, SELinux policy, assertion or test count was relaxed, and no runtime compilation was introduced. Versioned fixture/history inputs and failed observations are delivered with their successful rechecks.

Limits: recorded Linux x86_64 distributions and KDE/Plasma states only; physical devices, live SMB/SFTP and a complete GNOME session were not certified by this matrix. This work prepares local release files and does not install the applications on the workstation or upload a public release. Working tree, no new commit.

Final DEB SHA256: 0a90f799e21921a74fb80fb75226ed76ca0c78c45687c3b48b10485b97518462
Final RPM SHA256: 7aa748093a223f08424ecf91c5788c72ff973f5cebfc9e2a577e56fde7fd94c7


## 2026-11-28 19:42:14 Africa/Tunis — Place final Beta installers in their owning project

Reason: the founder requested each final DEB/RPM pair inside its project. The verified 0.1.0 Beta installers are now under work/releases/0.1.0-beta/deb and work/releases/0.1.0-beta/rpm. INSTALLERS-SHA256SUMS records the two relative paths and their SHA256 values. Existing identical files were retained; missing files were copied atomically from the completed local release. Both installer hashes match the tested release artifacts, and sha256sum -c INSTALLERS-SHA256SUMS passed. This is artifact placement only; no rebuild, application behavior change or workstation installation. Commit: none.


## 2026-11-28 20:04:26 Africa/Tunis — Prepare checked local Git and release candidates without publication

Reason: the founder explicitly requests completing all work needed before upload,
while retaining the prohibition on uploading. Clarify local-preparation policy:
checked copies, initial local commits and curated attachments may be prepared;
remote creation/push/public release remain separate owner instructions.

Synchronize Explorer CHANGELOG, testing, Debian/Fedora guides and release policy
with the accepted final Beta installers. Add docs/release-validation-20261128.md,
cross-check all ten installed/lifecycle receipts and forty passing Preview cases
per state, and verify the official desktop workflow's nineteen passed gates.
Historical package evidence remains unchanged.

Prepare each initial public commit in a fresh checked copy so the original
mixed development index, working builds and raw QA remain intact. Export through
the project's public-source tool, use only its checked inventory, exclude the
local export manifest from Git, and verify staged blob hashes against the exact
reviewed source files. Keep original notices, licenses, approved images and
native inputs unchanged. Run publication/tool checks in the clean candidate;
record exact test counts, commit IDs, file inventories and asset checksums in
the separate local review receipts. These local IDs do not identify a hosted
revision or a binary rebuilt from the later documentation changes.

Curate only tested DEB/RPM files, reviewed source archives, corresponding native
build source, original notices, a short validation summary and SHA256SUMS.
Preserve sealed build-source archives as historical inputs; current documentation
is in the reviewed source copy. Raw profiles, QA tools/logs, private environment
inventories and VM data stay outside the release selection. Explorer's pinned
Dolphin and FFmpeg source inputs are supplied separately with their notices.

Checks observed before freezing: current public-source inventories pass with no
errors; all six installer files match their accepted hashes; existing final
native/runtime/lifecycle receipts have been cross-checked. Only Markdown/policy
text changed in the development checkouts, and their original Git index hashes
are unchanged. Final clean-copy test and archive results are recorded in the
local publication review; no application/native tests are rerun for these docs.
No host installation, desktop change, package rebuild, remote or upload.
Local commit identifiers: recorded separately after this source snapshot.


## 2026-11-28 20:07:22 Africa/Tunis — Clean publication candidate verification

The freshly exported local candidate passes 103 Python publication/tool
regressions, with zero failures. These are clean-copy source checks, not native
application reruns. The checked/staged inventory matches the reviewed worktree
byte-for-byte, including all pinned binary resources. Original development
indices remain unchanged. Initial local commits, candidate tags, reviewed-source
archives and final checksums are recorded in the separate local review output;
no remote, upload or public release is created.

For the initial import, retain pre-existing blank lines at EOF instead of
rewriting tested native files. Unified source-patch context lines and imported
license formatting have explicit whitespace attributes where applicable. The
staged check uses core.whitespace=-blank-at-eof for inherited EOF blanks; all
source bytes, original copyright texts and patch application inputs remain
unchanged. Later commits continue to use normal source/privacy checks.

Selected release material retains the six tested installer hashes across the
suite, sealed matching build sources and original notices. Only reviewed
validation summaries are selected; the combined private QA/evidence bundle is
not a public release attachment. Current documentation is supplied separately
from the immutable build snapshots. Final candidate manifests, hashes and commit
IDs are local review records. No host application installation or rebuild.


## 2026-11-29 10:20:10 Africa/Tunis — Publish the first public 0.1.0 Beta

Reason: the founder explicitly authorizes uploading this project under
Winix-Project and publishing the ready DEB/RPM as 0.1.0 Beta. Use the already
existing empty public repository and the checked local source candidate.

README now links the Beta release and exact DEB/RPM filenames; CHANGELOG records
the actual publication date, 2026-11-29. AppStream's development/build date stays
2026-11-28, and tested installer/source hashes remain unchanged. Explorer's
current package guides use the same release link. The Actions push trigger is
limited to main, with pull-request/manual runs retained, so pushing the release
tag does not duplicate a complete branch build. No runtime code changed.

Verify pinned Actions commits, source selection, workflow syntax and exact local
assets before pushing. Set repository description/homepage/topics and enable
private vulnerability reporting. Push main and the annotated Beta tag without
force. Create a draft prerelease, upload only the reviewed attachment list and
verify remote asset hashes before publishing. Inspect the actual hosted checks
separately; no hosted success is inferred from the earlier 130 local tests.
Publication IDs, hosted run URLs/results, download/hash verification and exact
completion times are recorded with the local publication receipt. This log
entry precedes upload and does not manufacture a hosted test result.

The publication commit changes documentation and CI triggering only. Recreate
its reviewed-source archive and checksums; preserve the exact earlier sealed
build sources and all original notices. The DEB/RPM are not rebuilt from this
later documentation commit. No host installation, desktop default change,
private QA upload or rewrite of the original development index is performed.

## 2026-11-29 10:57 Africa/Tunis — Match GitHub release download filenames

GitHub normalizes the tilde in an uploaded asset filename to a period. Use `winix-explorer_0.1.0.beta_amd64.deb` in public download links and checksums. The binary bytes, SHA-256, internal Debian version `0.1.0~beta` and completed package validation are unchanged. Earlier local build names remain valid historical records. Update the README, release validation filename mapping and accompanying reviewed-source archive before publishing the draft release. The initial unpublished Explorer tag is moved once to this documentation correction with an explicit lease on its previous object; no published release is rewritten. No application source or installed integration changes.

## 2026-11-29 10:57 Africa/Tunis — Correct hosted container checkout ownership

The first hosted Actions run (46249692471) stopped in public-source inspection because Git rejected the mounted workspace as dubiously owned inside the Debian container. Add only the exact GITHUB_WORKSPACE path to safe.directory in that disposable job before source inspection. This CI setup change does not alter application code, binary packages or host Git configuration. Repeat the hosted checks for the corrected commit and retain the failed run as history.

## 2026-11-29 11:43 Africa/Tunis — Make release downloads and installation easy to find

Reason: the owner requests familiar Download/Install instructions for the three published applications. Add a Download & install jump link and a Releases link after the full introduction. Replace the Linux availability heading with Download and install, keep the existing package/architecture and compatibility tables, and link both the current Beta release and the releases index. Include one curl download and one native package-manager install command for each of Debian/Ubuntu DEB and Fedora RPM. The exact v0.1.0-beta URLs intentionally address the published prerelease rather than a stable-only latest redirect. Add the installed Explorer launch command and link its optional default-file-manager/dialog setup. Update the four incoming README section links after renaming Linux availability.

Affected files: `README.md`, `docs/development-log.md`, `features.md`, `CONTRIBUTING.md`, `docs/desktop-integration.md`, `docs/building.md`. These are documentation and navigation changes; existing product paragraphs, feature descriptions, screenshot paths/order, credits and runtime behavior are preserved. Published installer bytes, release tags and GitHub prerelease status retain their existing identities.

Observed verification: tools/check-public-source.py passed (757 files, 288 local Markdown links) and the existing publication suite passed 18/18 tests. Both installation shell blocks passed bash syntax checks; their package filenames match the published assets. Executed each README curl command anonymously in a temporary directory and compared its downloaded byte count and SHA-256 to the release asset record: both installer downloads for this project passed. All six downloads and all 45 existing publication tests passed across the three projects. The APT/DNF installation lines are documented and syntax/filename-checked, not executed on the workstation; the installed-package compatibility evidence remains the earlier release validation. No native build or package installation is part of this documentation update. Local verification receipts stay outside the public source; record the resulting commits and remote checks separately.

## 2026-11-29 11:53 Africa/Tunis — Keep local agent instructions out of public source

Reason: the owner requests that agent instruction files stay local across the Winix projects. Remove AGENTS.md from the published main-branch index with git rm --cached while retaining the exact local file. Add case-insensitive basename patterns for AGENTS.md and AGENTS.override.md to .gitignore and export-ignore attributes at any depth. Extend tools/public_source.py private() to reject those basenames independently of Git ignore rules, before opening their contents. Add root, nested, mixed-case and override instruction paths to the existing force-added-private-file regression fixture. Update docs/repository-content.md to classify instructions as local-only rather than public contributor guidance.

Affected paths: AGENTS.md (index removal only), .gitignore, .gitattributes, tools/public_source.py, tests/test_publication.py, docs/repository-content.md and this log. Local instruction bytes remain unchanged. This changes source publication policy; it does not modify application behavior or tested DEB/RPM bytes. Earlier commits, the published v0.1.0-beta tag and existing release archives retain their historical contents; removing a current tracked file does not rewrite public history.

Observed checks: all 103 project Python tests passed, including rejection of force-added instruction files before reading them. The public-source checker passed (756 files, 285 Markdown links), git check-ignore matched five representative case/depth variants and git check-attr reported export-ignore for each. tools/prepare-public-source.py produced and rechecked a fresh export; its manifest contains no agent instruction paths. The combined three-project test run passed 130 tests. Recheck the final export, current Git trees and instruction-file hashes after this log entry, then publish only the reviewed main-branch changes. Record exact revision/upload results separately. No installed application test, native rebuild, host installation or history rewrite is part of this policy update.
