# Winix Preview public development log

Historical local renderer benchmarks, workstation logs and captures are retained privately. They are not distributed as product screenshots or current reproducibility instructions.

## 2026-11-26 10:34 — Discover the distribution's ImageMagick ABI

Time zone: Africa/Tunis (24-hour time).

The parent project's first native Fedora package uses Fedora 45's ImageMagick 7
Q16HDRI library. The previous `CMakeLists.txt` searched specifically for Debian's
Q16 non-HDRI library and forced `MAGICKCORE_HDRI_ENABLE=0`. Use the installed
`MagickWand>=7` pkg-config imported target for the matching includes, quantum/HDRI
definitions and library. Keep the existing MagickWand rendering code, resource
limits and sandbox behavior. The dependency is already part of both maintained
distribution build lists. This change is limited to build discovery; it does not
designate another official release or install a workstation binary.

Reproduce the complete Fedora build and package checks through the parent's
[Fedora guide](../../docs/fedora-packaging.md). The task also compiles a small
pixel-export probe against both distribution libraries and records the resolved
HDRI/quantum values. Final observed results and remaining runtime limits belong
to the parent [development log](../../docs/development-log.md) and the task's
validation receipt; an unfinished build is not a verified backend.

At 11:10 in the same Fedora task, add the standard `ffmpeg` include suffix to
the existing architecture-aware FFmpeg header search. Fedora's development RPM
installs `libavformat/avformat.h` under `include/ffmpeg`; retain the Debian path.
All Preview/Office/helper/plugin targets compile with the native Fedora libraries.
The full staged application passes the shared payload checks across 21 ELF files.
The parent payload checker now explicitly selects the target's active AppArmor
conffile requirement while retaining every private-helper/security requirement;
all 87 Python tool tests pass. Runtime integration is recorded separately after
installation of the exact candidate.

At 12:05, the Fedora candidate completes all **40 installed Preview integration
tests with no skips** in a disposable Fedora 45 guest with a real delegated
systemd user manager and SELinux enforcing. An independent running worker has
seccomp mode 2, `NoNewPrivs=1`, zero effective capabilities, 512 MiB memory,
no swap, 32 tasks and one CPU quota. The Fedora Q16 HDRI=1 and Debian Q16 HDRI=0
compile/link/pixel probes both pass. The integration font mapping and deliberately
relocated negative-fixture library path are test setup; ordinary installed
startup and the live-worker probe use the package's RPATH. See the parent
[dated validation index](../../docs/validation/2026-11-26-fedora45.json) for exact
artifacts, evidence and remaining headless/desktop coverage limits. This is a
verified Fedora development candidate; the approved Debian bundle remains intact.

## 2026-11-25 11:29 — Selectable, wrapping Markdown text

Time zone: Africa/Tunis (24-hour time).

**Behavior and implementation:** formatted Markdown now uses a native read-only text control with selection, copy, headings/emphasis/lists/code/tables and pane-width wrapping. The worker still parses the file with HTML and external resources disabled, then sends a versioned bounded model. New `src/markdownmodel.{h,cpp}` validates every field and aggregate structure limit before `src/widgets/markdownview.{h,cpp}` constructs display text/formats with cursors. The host does not parse Markdown or HTML. Alternative text replaces images; link labels have no activation. Keep Source optional, retain selection/scroll/zoom across theme changes and hide the page counter. The CLI adds `--formatted` and retains legacy page rendering. Complex models fall back to the existing worker source backend with a metadata reason. CMake and README/architecture/security/format/backend/validation documentation are updated.

**Verification:** all four protocol/settings/model/widget CTest suites pass (7/9/31/58 passed QtTest results; one existing optional SMB skip). All 38 sandbox integration methods pass; the final Markdown selection passes again after list validation tightening. Model tests reject malformed and resource-bearing data, budget overflow and cross-frame lists; widget tests verify literal-markup handling, copy, selection, wrapping, live palettes, source position and zero raster requests. Focused checks pass at 100%, 125% and 200% offscreen scaling and on native Wayland. Visually inspect dark/light wide/narrow captures: readable native-sized text, wrapping Arabic, selected words, contiguous code shading and aligned bordered tables. The matching user-local core/widgets libraries, worker and CLI are installed with backups/checksum receipts; installed native widgets and all four installed Markdown integrations pass. Reopen running hosts. No Debian package or plugin/host rebuild and no commit revision. See the parent [development log](../../docs/development-log.md) for exact commands, limits, trust boundary, results and remaining SMB limitation. Local captures/receipts remain under ignored parent `work/qa-markdown-text-20261125`.

## 2026-11-25 10:49 — Transparent, theme-aware Markdown

Time zone: Africa/Tunis (24-hour time).

**Reason and implementation:** remove white fill from `src/worker/markdown.cpp` and white Markdown page backing in `src/widgets/previewwidget.cpp`. Render transparent pages with host text/link colors, derived code/header shading and table borders through the optional `markdownPalette` render field and its echoed reply. Normalize Qt's leading empty table-header paragraph found during visual QA. `PageView` invalidates only palette-sensitive Markdown rasters and releases stale replies without cache insertion, retaining the worker, scroll and zoom. HTML and external resources remain disabled. Update README and architecture/protocol documentation; add wide/pane color, transparency and live-palette regressions in `tests/widget_test.cpp`.

**Validation and installation:** the complete protocol/settings/widget CTest selection passes (7, 9 and 57 passed QtTest results; one existing SMB-fixture skip). All 36 native sandbox integration methods pass. Focused Markdown/source checks pass at 100%, 125% and 200% offscreen scaling and on native Wayland, including the installed worker/library pair. Visually inspect dark/light wide and narrow native widget captures with Arabic, links, code, lists and tables: no white page, readable palette colors and aligned table headers. Source/public checks pass. Atomically install the tested user-local worker and widgets library with backups and matching checksums; reopen running hosts to load the library. No Debian package rebuild or commit revision. See the parent [development log](../../docs/development-log.md) for commands, counts, installation scope and remaining SMB limitation. Captures and raw workstation receipts remain private under ignored parent `work/qa-markdown-theme-20261125`.

## 2026-11-24 11:20 — Extend the standalone image allocation allowance

Time zone: Africa/Tunis (24-hour time).

**Reason and implementation:** a reported 8639 by 4881 RGB PSD needs approximately 161 MiB for its image allocation and failed under the 96 MiB guard. `StandaloneImageAllocationLimit` in `src/worker/rendering.{h,cpp}` now temporarily sets 192 MiB for every standalone Qt image format and restores the preceding guard on exit. Update the image backend's callers and the Qt TIFF fallback in `magick.cpp`; retain the worker's 96 MiB default in `main.cpp` for embedded images outside the scope. Architecture and security documentation now describe that distinction. The sandbox's 512 MiB memory ceiling, disabled swap, watchdogs, 16 MiB output budget and non-image limits are unchanged.

**Observed checks:** the new integration regressions first reproduce the PSD and PNG failures with the previous worker. The updated worker accepts approximately 161 MiB standalone frames, rejects 200 MiB frames and truncated files through controlled errors, and still rejects the large image embedded inside a comic archive under the lower budget. The complete native sandbox integration run passes **36/36 methods, no skips**, and protocol/settings suites pass **2/2**. All 15 compared local PSDs render. The reported input reaches approximately 414 MiB peak total worker memory; synthetic frames at the exact 192 MiB allocation ceiling reach approximately 492 MiB for PSD and 268 MiB for PNG, without memory-limit or OOM events. The worker allocation guard is not a promise that all files within it fit the aggregate resource ceiling.

**Installation and reproducibility:** build the `winixpreview-worker` target, run `python3 -B tests/integration.py ../work/build-winixpreview/winixpreview-inspect -v` from this component, and inspect the parent [development log](../../docs/development-log.md) for scope and commands. Only the tested user-local worker was atomically installed; its checksum matches the build. The installed CLI passes both new regressions and renders the reported input at requested widths 1000 and 8192. Previous binary, checksum-checked rollback, source snapshots and raw resource receipts remain under ignored `work/qa-image-allocation-20261124` in the parent repository. Existing settings and source images are unchanged. Package rebuilding and full GUI validation were not part of this focused change. No commit revision exists yet.

## 2026-11-23 16:07 — Public repository integration

Time zone: Africa/Tunis (24-hour time).

Preview remains an independently buildable component with pinned engine sources and Cargo lockfiles. The parent repository now provides shared Debian dependencies, a checksum-pinned local Rust bootstrap, publication checks and public build/test/security guidance. The parser sandbox, renderer selection and normal installed runtime behavior are unchanged. See the [public preparation log](../../docs/development-log.md), [build guide](../../docs/building.md) and [validation instructions](validation.md) for scope and observed checks.

## 2026-11-23 16:44 — Full Explorer Debian package metadata

Time zone: Africa/Tunis (24-hour time). The generated `src/worker/calamine-rust/Cargo.toml.in` Office wrapper declares `GPL-3.0-or-later`, matching the existing Preview license, so the full Explorer package can retain accurate static dependency notices. No renderer behavior changed. Fresh package build and runtime checks are recorded in the root development log.

The [official Explorer release validation](../../docs/validation/2026-11-25-release-0.1.0.json) records the packaged Preview checks and their limits.
