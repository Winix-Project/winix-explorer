# Validation record

This record collects local development checks from 2026-11-09 through 2026-11-12. The tested environment used Debian 13, Qt 6.8.2, KDE Frameworks 6.13 and Debian's patched Winix Explorer 25.04.3 source. Re-run the checks for each distribution and package combination.

## Results

- Release build of the shared core, widget library, worker, viewer and inspection CLI succeeded.
- All six protocol, settings, widget/DPI and integration CTest entries passed in recorded runs. An earlier integration run exercised 30 test methods with no skips. The [integration test source](../tests/integration.py) lists the cases and their prerequisite checks for the current checkout.
- The real Winix Explorer adapter build succeeded. Its native smoke test passed F8/F11 shortcut checks, selection changes, preview content checks and independent panel toggling.
- A reported 662-second H.264 MP4 exposed an exact MIME match for Totem in Winix Explorer's default thumbnailer list. The installed Totem and FFmpegThumbs generators produced different scenes. With automatic provider selection, Winix Explorer's preview decoded the same scene as its Totem-generated icon at 220.587 seconds. The former 20% preview used a different scene around 132.4 seconds. In a separate profile enabling FFmpegThumbs, the adapter selected the frame at 134.701 seconds, matching that generator. Both native checks passed preview resolution and zoom assertions. Regression fixtures also distinguish seek direction and verify Totem's fallback when the first candidate is flat.
- The optional ImageMagick-disabled worker build succeeded.
- TIFF's second page rendered successfully through ImageMagick. A regression fixture covers that selection policy.
- The Winix Explorer patch applied cleanly in a dry run against the original extracted Debian source.
- Installed CLI and the separate-profile Winix Explorer launcher resolved and executed their binaries.
- The launcher's KDE appearance fallback was checked in a native Wayland session: dark file-view backgrounds and readable file names, with independent Winix Explorer settings.
- Loading-page and loading-preview messages were visually checked with dark and light application palettes in a Wayland window, including live switching back to dark. Unloaded pages use the panel background and theme foreground; the white paper backing is painted only once a rendered image is available.
- Widget regressions exercise physical-pixel requests at 100%, 125% and 200% display scaling, native-size small images, rotated JPEGs and text font zoom. Integration fixtures cover 2048 × 2048 output within the unchanged 16 MiB budget, tall images and high-resolution Markdown.
- A reported 1122 × 1402 PNG was compared in the native Winix Explorer window at 125% scaling. The corrected renderer supplied the physical pixel width requested by the viewport and passed zoom plus F8/F11 checks. A scrollbar-threshold regression verifies that zoom remains responsive. SVG rendering above its declared size is covered when Qt's SVG reader is installed.
- Wheel regressions compare page and text scroll distances, reject repeated decoding when more than three short pages are visible or the cache budget is exhausted, and preserve rendered pixels on height-only resize. The old implementation moved 3 logical pixels per notch versus 42 in the text control, and repeatedly decoded the fourth visible page.
- A reported 70 MiB, 108-page PDF was checked in native Winix Explorer under Wayland: wheel movement was 54 logical pixels per notch. The widget test also reached its final page, and exercised multi-page Markdown, a generated MP4 and CSV; page views moved 54 logical pixels versus 45 for the text control in that session. Native F8/F11, zoom and selection checks passed.
- Shell syntax checks and Python compilation succeeded.
- Pixel-based alignment regressions cover square, landscape and short portrait images, three wide pages that fit together, and overflowing content. They verify horizontal/vertical centering by rendered bounds, preserve the top origin for long content, and pass at 100%, 125% and 200% display scaling.
- Engine settings tests cover typed option validation, persistence independent of the host application name, preservation of unrelated preferences, atomic external-file replacement, invalid-value fallback and failed writes. Widget tests cover cancel/save, live video updates in two widgets, a mode change during startup, and settings access after a failed preview. Video fixtures render both modes and reject a second frame in single-frame mode; the CLI override leaves the saved preference intact.
- Single-image video fixtures verify an embedded PNG cover in MP4, named-cover priority in Matroska, encoded-size priority for unnamed covers, damaged/preferred/oversized-cover fallbacks, audio-only cover art in both modes, and a 3000 × 3000 cover within the unchanged output budget. A ten-second red/green timeline verifies the actual output frame at two seconds rather than the old one-second position. Sequence mode continues to render the timeline and its last sample when a cover exists. The installed worker passed cover and 20% checks; a native Wayland Winix Explorer preview displayed the embedded cover at the physical viewport width and passed zoom checks.
- The settings dialog and both video modes were visually checked in native Wayland widgets and the real Winix Explorer main window. The native Winix Explorer smoke suite passed all five test phases, including saving the mode through its Settings button, F8/F11, selection and zoom checks. These checks use isolated preferences.
- Image background regressions cover transparent PNG, SVG and ImageMagick MIFF previews at 100%, 125% and 200% scaling: the default application background, white/black/custom backing, unchanged opaque pixels, partial-alpha blending, preserved worker alpha, cancel/save, custom-picker cancellation, retained color when disabled and immediate updates in two widgets without redecoding. Persistence tests cover external changes, older configurations and invalid colors. Changing only image preferences leaves video workers running. The new image tests also passed in native Wayland widgets, and disabled/custom Settings screenshots were visually reviewed using isolated preferences.

- Settings explanations use native KDE contextual-help buttons. Regression checks exercise hover tooltips, mouse activation and Space-key activation at 100%, 125% and 200% scaling, including help while image controls are disabled. The same help checks passed on native Wayland, and screenshots of the compact dialog and both explanation popups were visually reviewed. One historical run used a locally extracted FFmpeg executable and libraries for video fixtures.
- Playback widget tests cover the new default, play and pause, successive seeks, end of stream, replay, hiding, selection clearing and opt-in autoplay at 100%, 125% and 200% scaling. The Winix Explorer smoke test switches through all three modes using the shared settings. It played and sought in synthetic MP4 and WAV fixtures and in two reported H.264/AAC MP4 files, including a 1080p video and a fragmented MP4. The audio tests received nonzero PCM and advanced the playback position through the local PipeWire audio output.
- A fragmented MP4 regression verifies that reading PCM ahead leaves the video cursor at the start, and that seeking beyond the end of audio still returns video frames. On a reported 640 × 360 H.264/AAC file, the maximum gap between presented frames after the first second fell from 250 ms to 59 ms in a 12-second run at 125% scale. A second run at 115 seconds and a 1080p60 fragmented fixture at 200% scale also completed without audio underruns after audio started. These measurements used the shared widget with the local PipeWire audio output. The reported file also passed playback and seeking in the Winix Explorer smoke test.
- Word regression checks render distinct pages, enforce the output pixel budget, reject an out-of-range page and leave ordinary ZIP files with a `.docx` suffix in the archive backend. After the Fontconfig fix, the installed CLI rendered all 13 local DOCX samples. The optional build without DocBoss and the Winix Explorer panel smoke check also passed. Diagnosis and measurements (historical local record, retained privately)
- On 2026-11-10, all six CTest suites passed with PowerPoint enabled. The widget test verifies first-four scheduling and demand rendering after scrolling. The integration test verifies distinct first and fifth slides through the sandbox and confirms that ordinary ZIP files with a `.pptx` suffix still open as archives. The installed inspector reported a controlled error on a damaged PPTX. The Winix Explorer panel passed display resolution, scrolling and zoom checks with a reported Arabic PPTX and a legacy PPT on Qt's offscreen platform. Measurements (historical local record, retained privately)
- Excel regression tests verify Arabic sheet names and cells, XLSX right-to-left layout, hidden-sheet filtering, a cached formula result, date and percentage formatting, and cells below and beside the first block. The Winix Explorer smoke test covers F8, tab changes and returning to another file. Both large local Excel samples reached their final populated row through the sandbox. Measurements (historical local record, retained privately)

Qt's offscreen platform and existing KIO shutdown paths produced warnings during the native smoke test. Its assertions passed. A human usability review in a normal Wayland session remains part of release validation.

## Runtime declarations

The [2026-11-09 capability snapshot](tested-capabilities.json) contains 11 backend descriptors, 393 syntax definitions, 91 Qt image-format keys, 271 ImageMagick format names and 359 FFmpeg demuxer names. It predates the Word, Excel, PowerPoint and EPS entries in the current backend registry. These are different units with overlapping coverage. Run the inspection CLI against the build being validated to see its actual declarations. Use the regression fixtures to verify individual formats.

## Reproduction

From the repository root, follow the [build prerequisites](../README.md#build-on-debian-13) and use the default directories under `work/`.

```sh
winixpreview_build_dir="${WINIXPREVIEW_BUILD_DIR:-$PWD/work/build}"
winixpreview_install_dir="${WINIXPREVIEW_INSTALL_DIR:-$PWD/work/install}"
cmake -S . -B "$winixpreview_build_dir" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$winixpreview_install_dir"
cmake --build "$winixpreview_build_dir" --parallel 2
ctest --test-dir "$winixpreview_build_dir" --output-on-failure
cmake --install "$winixpreview_build_dir"
"$winixpreview_install_dir/bin/winixpreview-inspect" --capabilities
```

The sandboxed tests need a working systemd user session and Bubblewrap. Provide `ffmpeg`, ImageMagick's `magick` command, DejaVu Sans and the [relevant Qt image plugins](formats.md#coverage) to cover the corresponding fixtures. Some cases skip when an optional backend, plugin, font or tool is unavailable. The network case needs the separate fixture share below. To launch the viewer with this layout, use `"$winixpreview_install_dir/bin/winixpreview"`. Follow the [Winix Explorer adapter instructions](../integrations/winixexplorer/README.md) to build its native smoke target.

## Network preview

Generate the fixtures with `ffmpeg` and its `libx264` encoder available. Use a build with KIO enabled and have `kio-extras` and `kio-fuse` available in the test session. Share the fixture directory as a read-only SMB share on a test server. Preserve the sparse MP4 and PDF files when placing them on the server to keep disk usage low. The three large MP4 fixtures place the `moov` atom near the end of each file and are exactly 1 GiB, 1 GiB plus one byte, and 8 GiB.

```sh
python3 tests/network_fixture.py /path/to/test-share
QT_QPA_PLATFORM=offscreen WINIXPREVIEW_TEST_NETWORK_URL=smb://server/test-share \
  "${WINIXPREVIEW_BUILD_DIR:-$PWD/work/build}/widget-test" hybridNetworkPreview
```

The widget test checks downloaded text, on-demand PDF and MP4 raster output, rejection of oversized PDF, MP4 and text files, and cancellation of an explicit download when the panel closes. It raises the limit to 2 GiB to reopen an MP4 that exceeds 1 GiB, renders the 8 GiB fixture at the highest setting, and lowers the limit to 64 MiB to reject it again. The native Winix Explorer `networkSelection` smoke test checks the small text file and both sides of the default 1 GiB MP4 limit. [Widget test](../tests/widget_test.cpp) · [Winix Explorer adapter checks](../integrations/winixexplorer/README.md)

During the initial network preview implementation on 2026-11-12, all six CTest suites passed sequentially on Debian 13. One earlier parallel run reached the deadline in the Word fixture. The SMB widget test and the native network and local selection tests passed in the Winix Explorer predecessor of Winix Explorer. The loopback SMB2 server delivered about 153 KiB for the 40 MiB PDF and 330 KiB for the 2 GiB MP4 during the widget test. Both produced their first raster in about 0.2 seconds on loopback. Under the former network-only size exception, the same 2 GiB fixture was rejected as an ordinary local input and rendered through a read-only SSHFS mount. The timing describes the synthetic fixtures and loopback server.

A separate password-protected SMB2 fixture passed with its test account. KIO returned a file-not-found error during the probe of the existing Windows test share, so that share remains unverified. The SSHFS check used a local SFTP fixture through the mount.

## Release status

This is version 0.1.0, an engineering preview. Rich spreadsheet formatting, additional host adapters and an independent security review remain future work. The sandbox and native host checks described here were run locally in a user session.

## Selectable Markdown reproduction

Build `winixpreview-worker`, `widget-test`, `markdown-model-test` and `winixpreview-inspect`. Run `ctest --test-dir "$winixpreview_build_dir" -R '^(protocol|settings|markdown-model|widget)$' --output-on-failure` and the sandbox integration script. The focused widget cases are `markdownFollowsPalette` (wide and narrow panes), `markdownRejectsInvalidModel` and `markdownSourceKeepsItsChunk`. Repeat them with `QT_QPA_PLATFORM=offscreen` at `QT_SCALE_FACTOR=1`, `1.25` and `2`; set `WINIXPREVIEW_MARKDOWN_TEXT_SNAPSHOT_DIR` to a private output directory to capture their synthetic fixtures. Use `QT_QPA_PLATFORM=wayland` in a native KDE session for desktop visual and clipboard checks without changing desktop preferences.

The widget cases require selectable/copyable formatted text, hidden Markdown markers, retained Arabic/emphasis/list/table content, width reflow, live palette colors, visible table borders/header shading, selection/scroll/zoom retention, source-block retention and zero raster requests. The model suite rejects malformed, oversized, inconsistent and resource-bearing structures; literal markup remains plain text. Sandbox integration verifies actual parsed models, denied external resources, controlled source fallback and legacy page rendering. Inspect the model separately with `winixpreview-inspect --formatted sample.md`.
