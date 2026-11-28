# Coverage

Winix Preview selects backend families using content and installed libraries. Text support applies to readable text regardless of filename extension. KDE definitions add syntax coloring and filename matching. Their definition count, wildcard count and language count are different measurements.

**Maximum preview file size** applies to local files, mounted shares and network URLs. The default is 1 GiB and the settings range is 64 MiB to 8 GiB. Format-specific limits still apply. See [network acquisition and settings](architecture.md#engine-settings) for the automatic download cap.

Image support follows `QImageReader::supportedImageFormats()`. This includes Qt's built-in readers and installed plugins. On Debian 13, `qt6-image-formats-plugins` and `kimageformat6-plugins` add readers, and `qt6-svg-plugins` supplies the standalone SVG image reader. The PowerPoint backend uses the `libqt6svg6` library to rasterize slides. Decoder declarations can include aliases and formats whose particular file variant or external-helper requirement causes rendering to fail inside the sandbox.

The optional ImageMagick 7 Q16 backend adds a second image decoder family. It queries the installed coder list and applies memory, disk-cache, thread and geometry limits. A coder declaration may cover reading, writing or a helper-based format. The report therefore retains the distinction between available declarations and verified reading. MIFF is included as a regression fixture for this additional path.

TIFF is routed to that backend when enabled, because it exposes directory/page navigation on the tested Qt release. If ImageMagick fails to read a directory, the worker tries the corresponding Qt TIFF page within the same request deadline. The Qt-only build can expose a first-page preview when its installed reader lacks directory navigation.

The standalone AVIF, HEIF, HEIC, TIFF and WebP readers have a separate allocation ceiling for codecs that create a source raster before resampling. SVG and SVGZ render at the output dimensions. Vector files larger than 512 KiB are capped at 768 pixels on their longest edge to keep large previews usable. The KDE camera RAW reader prefers an embedded preview when available. Opaque pixel buffers that lack the dimensions and layout needed for decoding fall back to hex.

EPS with a DSC bounding box uses the optional in-process Ghostscript 10 backend under the existing worker sandbox. The capability report includes `epsRendering` to indicate runtime availability.

PDF uses Poppler. Archive listing uses libarchive's built-in format and compression support. EPUB chapter text and comic pages use bounded archive reads. Video/audio detection uses FFmpeg probing with a minimum confidence score. Successful opening still depends on available stream decoders and the document itself.

New profiles use video playback by default. **Single frame** prefers a readable embedded cover, then chooses a frame using the host's thumbnail policy. In that mode the standalone viewer samples at 20% of the duration when it needs a video frame. Named covers follow KDE FFmpegThumbs' priority and other covers use encoded size. The scrollable sequence uses the video timeline, up to 600 samples. The inspection CLI accepts `--video-preview` to select the mode and `--thumbnail-policy` to compare providers.

Playback uses FFmpeg software decoding and limits video frames to 1280 pixels per edge and 921,600 pixels total. Audio is resampled to stereo at 48 kHz. The output requires a compatible Qt audio device. Seeking depends on the media container. Audio files use the player with embedded cover art when available, and the inspection CLI retains text metadata and cover export.

```sh
winixpreview-inspect --capabilities > capabilities.json
```

The command reports the installed worker's backend declarations, image keys, syntax definitions and FFmpeg demuxers. The `network` field describes the sandboxed worker. SMB and SFTP acquisition belongs to the host widget. A successful rendered fixture provides stronger evidence than an advertised capability. See the [validation record](validation.md#runtime-declarations) for the dated capability snapshot.

The first regression set exercises web/source extensions and an unknown extension, Arabic UTF-8 and UTF-16, a multi-byte character crossing text-block boundaries, final text and PDF pages, a renamed image, a renamed ZIP, traversal-like archive names, Markdown, a font, EPUB chapter order, comic pages, WAV metadata, video frames, FIFO rejection, selection cancellation and widget visibility.

Large text navigation uses bounded blocks. Copying spans the currently displayed block. Page images use a cache bounded by 48 MiB and 128 entries, with visible pages prioritized and immediate neighbors prefetched while idle. Mixed PDF page sizes are fitted into uniform slots based on the initial page aspect ratio. Comics currently use case-insensitive filename ordering. EPUB initially shows chapter text, with embedded artwork and complex publication layout scheduled for later work.

HTML, CSS, JavaScript, JSX and other source formats open as readable source text. Markdown has a selectable formatted text view that wraps to the pane width, plus an optional raw Source view. The worker parses inputs up to 2 MiB with embedded HTML and external resources disabled, and exports a bounded text/formatting model. Images display alternative text and links are styled labels without activation. Overly complex models fall back to source text; see the model budgets in [the security model](../SECURITY.md). The CLI retains paginated `--page` rendering and adds `--formatted` model inspection.

DocBoss renders `DOC` and `DOCX` pages directly. It lays out the document when it opens and paints requested pages as you scroll. The worker accepts Word files up to 128 MiB and documents with up to 10,000 laid-out pages, subject to the shared time and memory limits. Password-protected files require a password and are unavailable in the preview.

Calamine reads `.xlsx` and `.xls` into a read-only grid with row and column headers and tabs for visible worksheets. The preview reads XLSX cells as requested, uses each sheet's saved RTL direction, and displays basic colors, font emphasis, alignment and common percentage formats. XLS is parsed at open and shown as values with basic type formatting. Dates and cached formula results appear as values. The grid uses uniform cell sizes and displays a merged cell's value in its original cell. Charts, macros, formula recalculation and password entry are outside this preview. The input limits are 128 MiB for XLSX and 64 MiB for XLS, within the shared worker limits.

Web-PPT provides static `PPT` and `PPTX` previews through QuickJS and Qt SVG. The worker accepts up to 64 MiB for PPT and 256 MiB for PPTX, with at most 10,000 slides and the shared time and memory limits. Visible slides have priority, and the first four are prepared one at a time. Later slides render when they enter the viewport. If one slide cannot be drawn within the limits, it shows a placeholder and the other slides remain accessible. Other Office formats use generic archive, text or hexadecimal views where applicable.
