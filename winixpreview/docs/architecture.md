# Architecture

## Boundaries

```mermaid
flowchart LR
    A[File-manager adapter or standalone viewer] --> B[PreviewWidget]
    B --> C[Session and bounded IPC]
    C --> D[systemd resource scope]
    D --> E[Bubblewrap namespace]
    E --> F[Worker backend registry]
    F --> G[Format-specific parsers and renderers]
    G -->|bounded preview data| C
```

`winixpreview-core` owns process lifetime, file opening, request deadlines and frame validation. It depends on Qt Core, Gui and Concurrent. `Session` configures the launcher, then reads frames, negotiates the protocol and dispatches replies through separate methods. Opening a filesystem path occurs on a background task. A generation number prevents an old file-open result from starting a worker after the selection changes.

With KIO enabled, the widget resolves selected `smb://` and `sftp://` URLs on the host. It uses the reported size and a recent transfer rate for the same server to decide whether to download a temporary snapshot. An automatic download targets about 10 seconds and is capped at 128 MiB or the configured preview limit, whichever is smaller. Without a usable rate estimate, only files with a known size up to 32 MiB are candidates for automatic download. Files named `.pdf` or `.mp4` can switch to on-demand access through KIO Fuse. The worker uses the normal backend selection on the pinned file. The widget can offer **Download for Preview** for eligible files when an automatic download or direct read is unavailable. Mounted network files can also be opened as filesystem paths. The inspection CLI takes filesystem paths, while the standalone viewer and the shared widget also accept the supported URLs.

`winixpreview-widgets` provides a host-independent `PreviewWidget` that owns the toolbar and routes worker replies to the specialized views. `TextView` keeps one bounded block and tracks its own pending request, navigation, highlighting and zoom. Switching between formatted Markdown and its source keeps the current text block until the selection is reloaded. Code highlighting uses trusted installed KDE definitions and is disabled for lines longer than 8192 characters.

`PageView` prioritizes visible pages, then prefetches the immediate neighbors after 80 ms of idle time. Its cache is bounded by 48 MiB of pixel buffers and 128 entries. This allows multiple short pages or video samples to remain visible without repeatedly evicting and decoding the same page. Offscreen pages are evicted first, and pages that cannot fit are deferred until scrolling or the rendering size changes. Images arrive as checked raw RGBA after decoding in the worker.

For PowerPoint, the same view requests the first four slides one at a time after the initial visible requests, using the idle timer. Slides beyond the first four render when they enter the viewport. The image cache keeps up to eight slide rasters within the 48 MiB budget. Web-PPT opens PPTX packages lazily in QuickJS and releases each slide's expanded resources after use. It parses legacy PPT into a bounded model once, then draws requested slides. The worker's PowerPoint graphics code handles embedded images, validates generated SVG and rasterizes slides with Qt SVG.

The Excel grid requests visible blocks of 32 rows by 16 columns and keeps up to 64 blocks from the active sheet. It sends one request at a time and discards an older sheet's reply after a tab change. Calamine retains the active XLSX XML stream for forward scrolling and a bounded band of cells for horizontal movement. It reopens the stream for uncached earlier rows. A small local patch exposes the RTL flag from the first worksheet view. The XLS parser loads the workbook at open.

Page layout uses logical widget coordinates; render requests use physical pixels calculated from the current viewport device-pixel ratio and zoom. Moving between screens invalidates rendered pages. Height-only resizing retains cached pixels when the requested raster width is unchanged. Scroll steps use font metrics, so wheel movement follows Qt's desktop line-scroll setting rather than moving one pixel per line. Small raster images keep their native size at the initial fit setting; explicit zoom may enlarge them. Final image drawing uses smooth resampling. Text zoom changes the native text widget's font size.

Page rasters are bounded by 4,194,304 pixels and 8192 pixels per edge, with at most 16 MiB of pixel data per reply. Video playback has a tighter frame budget. When requesting decoder scaling for a raster image, the worker allows an intermediate size up to twice the target dimensions before the final reduction. All standalone Qt image reads, including PSD and the Qt TIFF fallback, temporarily use a 192 MiB image allocation guard. The previous guard is restored after each operation, retaining the worker's 96 MiB default for embedded images such as comic pages and media covers. The complete worker process tree remains limited to 512 MiB with swap disabled. The image guard bounds an individual allocation rather than the sum of decoder, resampling and protocol buffers. PDF and formatted text are rendered again at the requested physical resolution within the page budget. The budget can limit detail at extreme zoom or aspect ratios.

Formatted Markdown opens in `MarkdownView`, a read-only native text control with selection, copy, font zoom and wrapping to the current pane width. The worker parses Markdown with embedded HTML and resource loading disabled, then exports a versioned model containing only text runs, whitelisted emphasis flags, paragraphs, headings, quotes, lists, rules and flat tables. The host validates the entire model before constructing a document with text cursors. It never calls `setMarkdown()` or `setHtml()` on file-derived content. Images become their alternative text; link labels retain styling without resource targets or activation. The host still performs Qt text layout and painting.

The view caches the validated model. Theme changes rebuild presentation colors while retaining selection, zoom and scroll; resizing reflows the document. Body text, links, code shading, table headers and borders follow the host palette. Source view remains available separately and keeps its current source block when returning to the formatted view. Inputs exceeding the model's text or structure budgets open through the existing source-text backend with a `formattedFallbackReason` in metadata. Parsing remains isolated; no in-process parser fallback is used.

The inspection CLI retains `--page` rendering and transparent RGBA pages for compatibility. Its optional render `markdownPalette` background/text/link object and echoed reply remain supported. `--formatted` instead retrieves the same checked document model consumed by the widget. Older workers without `formattedTextVersion` continue through the legacy page path.

`winixpreview-worker` owns the backend registry and document libraries. Backends share one internal interface and a common response protocol. Each selection gets a new worker process with a fresh document state. The initial implementation compiles backend modules into that executable. Its internal C++ interface can change during the 0.x series. Third-party backend development requires a worker rebuild.

Page alignment uses the complete stack height, including page spacing, rather than a single-page condition. Stacks that fit the viewport are centered as a group; overflowing stacks retain their leading margin and scroll origin. Height-only resizing recalculates alignment without invalidating cached page images.

## Public integration

```cmake
find_package(WinixPreview 0.1 CONFIG REQUIRED)
target_link_libraries(my_file_manager PRIVATE WinixPreview::Widgets)
```

```cpp
auto preview = new WinixPreview::PreviewWidget(parent);
preview->setUrl(selectedUrl);
// On empty or multiple selection
preview->clear();
```

The host owns selection, tabs and its own docking layout. The widget owns preview lifecycle and display. A new file-manager adapter connects those existing host events to `setUrl()` and `clear()`. It contains no document parsers or format-extension list.

## Engine settings

`PreviewOptions` in `WinixPreview::Core` is a typed value object, independent of the preview widgets and file-manager adapters. `Settings::instance()` owns the user preferences, using explicit Winix Preview organization/application names with Qt's INI user scope. It never uses the embedding application's identity. Access it on the application main thread. Writes are synchronized before live options change; failed saves leave the current options unchanged. Unrecognized persisted values fall back to defaults. File and directory watching tracks atomic configuration-file replacement, including saves from another host process using the same configuration environment.

The shared **Settings** action opens a modeless dialog owned by the preview widget; hosts can also call `PreviewWidget::showSettings()` from their own menu. Settings remain accessible without a selected file and after a preview failure. Saving broadcasts `optionsChanged`. A changed video mode reopens affected video widgets, with startup metadata checked before displaying the result. Image and Excel background changes repaint open previews from the cache without reopening a worker.

The Settings row helper keeps labels aligned to the leading edge with semibold weight. Supplementary descriptions belong in a `KContextualHelpButton` beside the associated control, rather than permanent paragraphs. The standard KDE component provides hover tooltips, a popup on click or keyboard activation, and accessible help text. This is the convention for future settings as well; rows without additional explanation need no help button. Validation errors remain visible. WidgetsAddons 6.2 or later is a private dependency of the widget library, with no added dependency in the core or worker.

`Session::open(url)` takes a snapshot of shared preferences. `Session::open(url, options)` supports a per-session override without persisting it. For example:

```cpp
WinixPreview::PreviewOptions options;
options.videoPreviewMode = WinixPreview::VideoPreviewMode::SingleFrame;
session.open(selectedUrl, options);
```

`videoPreviewMode` accepts `playback`, `single-frame` and `frame-sequence`. Playback is the default for a new profile and applies independently to audio files. Playback posters and single-frame mode prefer a readable image marked `AV_DISPOSITION_ATTACHED_PIC`. The worker ranks `cover_land`, `small_cover_land`, `cover`, and `small_cover` in that order, using the filename before its first dot. Other attached images are ranked by encoded byte size. Equal priorities retain stream order. An unreadable or oversized cover is skipped in favor of the next candidate, then the video frame.

Embedded images are decoded in the worker through the same Qt image policy as normal images, with a 32 MiB encoded-input guard and a retained image within the existing pixel budget. Rendering resizes those pixels smoothly for the viewport and preserves small covers' native size.

Hosts can call `setVideoThumbnailPolicy()` before opening a file. This hint is separate from saved preferences. The Winix Explorer adapter uses the enabled KIO thumbnailers and matches exact MIME types, inherited types, then the family wildcard. The worker supports three policies.

- `exact-position` selects the frame at the requested percentage, which defaults to 20%.
- `ffmpegthumbs` rounds the target to whole seconds and seeks forward to a keyframe. Winix Explorer supplies the first configured seek percentage.
- `totem` seeks to keyframes at one third, two thirds, 10%, 90%, and half of the duration in that order. It selects the first candidate with sufficient pixel variance.

The worker decodes the selected frame with FFmpeg and retains it within the existing pixel budget for zoom and resize. The adapter passes a policy name and a bounded percentage. The frame is generated from the input video, so a cached icon from an earlier provider or a different decoder can look different. The inspection CLI accepts `--thumbnail-policy` for per-file comparisons.

Frame-sequence mode retains evenly distributed positions up to the existing 600-image limit and uses the actual video stream. The inspection CLI's `--video-preview` flag overrides only its current invocation.

The shared playback view uses themed play/pause controls and a seek slider. The worker decodes with FFmpeg, sends raw RGBA frames and resamples audio to fixed stereo PCM. Separate demux cursors on the same pinned file allow the view to refill audio or video through the existing one-request channel, regardless of the container's packet order. The view queues up to eight video frames and requests audio until the PCM queue reaches 500 ms. It primes playback with 300 ms of PCM when available and requests a 500 ms device buffer. The actual device buffer can differ. Qt Multimedia's `QAudioSink` provides the audio clock and output. Silent video uses a monotonic clock. Seeking flushes both cursors and the host queues, and changing or hiding the selection stops output and cancels the session. `mediaAutoPlay` defaults to false and persists as `media/autoPlay`.

`imageBackgroundEnabled` defaults to `false`; `imageBackgroundColor` defaults to `#ffffff` and accepts an opaque `#RRGGBB` string. They persist as `images/backgroundEnabled` and `images/backgroundColor`. The dialog offers white, black and a custom color picker, enabled only when a solid background is selected. Disabling retains the chosen color. Invalid stored image values fall back independently of the video mode. The host applies the background only for the `image` and `imagemagick` backends; PDF, fonts, comics and media retain white page backing. Formatted Markdown uses the host window background and palette independently of the image preference. Transparent image pixels otherwise reveal the application window palette. Workers continue to return RGBA without flattening alpha; the inspection CLI's exported pixels are unaffected by this presentation setting.

To add a preference, update its persistence mapping, dialog and relevant engine components. Adapters need no setting-specific code. Document its protocol value, default, validation and affected preview families, and cover persistence plus rendering behavior with regression tests. The sandbox and per-format resource limits are fixed.

`excelWhiteBackground` defaults to `true`, persists as `excel/whiteBackground`, and applies to the worksheet viewport in XLSX and XLS previews. The setting is a boolean in `PreviewOptions`. A missing or invalid stored value uses the default. The viewport supplies the white surface and selects workbook colors from the cached cells, with black for automatic text. The disabled setting uses the host palette and the original cell brush policy.

`preview/sizeLimitBytes` stores the file size limit as an integer. The allowed values are 64, 128, 256 and 512 MiB, and 1, 2, 4 and 8 GiB. A missing or invalid value uses 1 GiB. A limit change reloads the selected widget preview and cancels any ongoing acquisition. KIO checks the reported size and counts downloaded bytes. Automatic downloads use the smaller of the configured limit and 128 MiB. The same configured ceiling applies to direct reads and explicit downloads.

`Session::setWorkerExecutable()` supports explicit application packaging. Otherwise the launcher looks beside the host executable, in a relative `../libexec/winixpreview` directory, then in the build-configured install directory. A distributor should configure the final install prefix when building the library.

## Protocol version 1

Frames use an eight-byte prefix. The first unsigned big-endian 32-bit number is the JSON header length. The second is the binary payload length. A header must be an object of at most 64 KiB. Payloads are at most 16 MiB. Fragmented and coalesced frames are accepted. Invalid lengths or JSON terminate the session.

The worker sends `hello` with protocol version 1 after initialization and syscall restriction. The client then requests `open` or `capabilities`. The `open` request carries an optional `inputLimitBytes` integer. The worker accepts the eight settings values and uses 1 GiB when the field is absent. For a custom limit, the client requires the `configurableInputLimit` flag in `hello`. The capability report gives the default as `inputLimitBytes` and the absolute ceiling as `maxInputLimitBytes`.

The session assigns each request a monotonically increasing numeric `id`, including `open` and `capabilities`. Each response must match the outstanding request. One request can run at a time, with up to 16 additional requests queued. The worker startup deadline is 12 seconds. Once it is ready, each operation has up to eight seconds for a local file or downloaded snapshot, or 20 seconds for direct reads from a recognized network filesystem. A timeout cancels the session.

Text replies carry UTF-8 in the payload and a zero-based block or chapter number. The text view accepts up to 4 MiB and checks that the block number matches its outstanding request. Successful render replies carry `width`, `height`, `page`, `format=rgba8888`, and packed RGBA bytes. The host verifies dimensions and exact payload length before constructing a `QImage`. A `pageError` reply identifies a page that could not be rendered, allowing the view to show a placeholder and continue with other pages.

Markdown metadata advertises `formattedTextVersion: 1` in addition to its legacy `kind=pages` fields. A `markdown-document` request returns `format=markdown-model`, `modelVersion=1` and a UTF-8 JSON payload. The root has exactly `version` and `elements`; elements are `block` or `table`. Blocks contain text/flag pairs and bounded heading, quote, alignment, list, marker, code and rule fields. Tables contain a fixed column count and rectangular arrays of cells, each holding blocks. Nested tables and unknown fields/types are rejected. No URLs, HTML, image data, font names or arbitrary Qt properties are accepted as formatting.

The shared decoder limits payloads to 8 MiB, aggregate text to 2 MiB, blocks/visual lines to 16,384, runs to 65,536, each block to 32,768 UTF-16 characters, table cells to 4,096, columns to 64 and list/quote indentation to eight levels. Lists accept only disc, circle, square and decimal styles; identifiers cannot cross table-cell boundaries. It rejects inconsistent list definitions and control characters that could create hidden paragraphs or embedded objects. All validation precedes document construction; malformed replies fail the preview. Worker-side serialization enforces structure limits during traversal and validates its completed model as well.

Excel opens with `kind=spreadsheet` and an ordered `sheets` array. A `spreadsheet-cells` request sends a zero-based `sheet`, `row` and `column` aligned to a grid block. The reply echoes those coordinates and includes `rows`, `columns` and `rightToLeft`. The payload is a bounded UTF-8 JSON array of sparse cells. Each entry contains the relative row and column, plain text, formatting flags and foreground/background ARGB values. With `sourceColors: true`, the worker appends the workbook's resolved font and fill colors for the white-sheet view. A zero color indicates automatic text or no fill. The widget accepts both entry sizes and validates bounds and types before displaying the cells.

An `open` request may include `"options":{"videoPreviewMode":"single-frame"}`. Omitting the object or field preserves the default frame sequence, so existing protocol clients continue to work. Known fields reject invalid types or values; unknown fields are ignored for additive extension. Video metadata reports the applied `videoPreviewMode`, page count and descriptive `previewMode`. The worker receives only validated option values through IPC and never reads the user's settings file.

An optional `thumbnailPolicy` object in `open` carries `provider` and an integer `seekPercentage` from 0 to 95. Media metadata reports the policy and `previewSource` as `embedded-cover`, `video-frame`, or `frame-sequence`. A sampled single frame reports its seek target as `sampleTargetSeconds` and the decoded frame position as `sampleTimeSeconds`.

Media metadata advertises `playbackAvailable`, `playbackIndependentStreams`, `hasVideo`, `hasAudio`, `playbackDurationUs`, `playbackSeekable` and `posterAvailable`. Send `playback-seek` with `positionUs` to initialize or reposition the decoder. When independent streams are advertised, send `independentStreams: true` with the seek and `track: "audio"` or `track: "video"` with each `playback-read`. Clients that omit `independentStreams` retain the legacy interleaved read sequence. Each read returns one `stream` value. `video` carries packed RGBA and dimensions and accepts the request's `width`. `audio` carries up to one second of native-endian stereo signed 16-bit PCM at 48 kHz. Both carry `positionUs`. `pending` indicates that the worker reached its bounded decode iteration count and can be asked again. `end` indicates exhaustion of the requested track or the full interleaved timeline. Only `audio` and `video` carry a payload.

Only the launcher provides the worker's input file. Requests name the original basename for identification and syntax matching. They cannot request arbitrary filesystem paths. Metadata sizes, page counts and image dimensions have independent bounds.

## Cancellation and changes

Selecting another file invalidates pending file-opening tasks and disconnects the previous process callbacks before termination. Responses from that process cannot update the new selection. Hiding the widget cancels decoding. Showing it reopens the selected URL. Winix Explorer additionally forwards selected-file change events to refresh content.

The file descriptor pins the selected inode against path replacement. Another process can still modify the contents of that inode. Decoder faults caused by such changes remain inside the worker. File-manager adapters should forward their existing change notifications.

## Build layout

`include/winixpreview` is the host-facing API. `src/app` contains the standalone viewer and inspection CLI. `src/core` implements transport and process control. `src/widgets` contains presentation and network acquisition. `src/worker` contains document handling. `integrations` contains host-specific code. `CMakeLists.txt` and `cmake/` define the build and installation. `tests` contains test sources and fixture generators. Set `BUILD_TESTING=OFF` to build without test targets. The documented local build and install paths are `work/build/` and `work/install/`.
