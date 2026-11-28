# Winix Preview

See the [suite identity, installation and rollback guide](../docs/identity.md).

Winix Preview provides a reusable Qt preview widget, an isolated document worker, a standalone viewer and a Winix Explorer F8 panel adapter. The worker reads the selected file and returns bounded text, raw pixels or PCM audio to the host. File-manager adapters use the same public widget API.

Version 0.1.0 is an engineering preview targeting Debian 13, Qt 6.8 and KDE Frameworks 6.13.

## Current behavior

| Content | Preview |
| --- | --- |
| Text and source code, including HTML, CSS, JS, JSX, TSX and unknown text extensions | Read-only text, selection, copying and installed KDE syntax definitions |
| Large text files | 128 KiB blocks, previous/next controls and wheel navigation across block boundaries |
| PDF | Continuous page scrolling, fit and zoom, on-demand page rendering |
| Word documents (`DOC`, `DOCX`) | Direct page preview with DocBoss, continuous scrolling, fit and zoom |
| Excel workbooks (`XLS`, `XLSX`) | Read-only grid with worksheet tabs, horizontal and vertical scrolling, and basic formatting |
| PowerPoint presentations (`PPT`, `PPTX`) | Static slide preview with Web-PPT, QuickJS and Qt SVG. Visible slides are drawn first, the rest of the first four are prepared while idle, and later slides render as they enter view |
| Images supported by the installed Qt image readers | Display-density-aware fit and zoom, smooth resampling, native size for small images and accessible additional frames/pages |
| Additional image formats accepted by ImageMagick 7 Q16 | Bounded pixel rendering through an optional decoder module |
| Markdown up to 2 MiB | Paginated formatted preview and a source view |
| Fonts accepted by Qt's font engine | A specimen including Latin and Arabic text |
| Archives recognized by libarchive | Bounded entry listing, discovered from file contents |
| EPUB | Chapter text in spine order, with chapter navigation |
| CBZ, CBR, CB7 and CBT | Image pages read directly from the archive |
| Video recognized by FFmpeg | Play, pause and seek, with single-frame and scrollable frame sequence modes |
| Audio recognized by FFmpeg | Play, pause and seek, with available cover art |
| Other binary files | A paginated hexadecimal view |

Source files are displayed as code. EPUB preview currently extracts chapter text. Archive listing and hexadecimal viewing expose container entries and raw bytes.

Page-based content is centered horizontally and vertically whenever the complete page stack fits the viewport, regardless of page count. Larger stacks keep their normal top origin and scrolling.

Hold **Ctrl** and scroll over an image, PDF, Word, PowerPoint or comic preview to zoom around the pointer. Scroll without Ctrl to move through the preview, and select **Fit** to return to the fitted size. Each newly selected file opens at its default preview size.

When a zoomed image or page exceeds the preview area, the pointer becomes a hand. Hold the left mouse button and drag to move around the preview.

The shared preview toolbar includes **Settings**. **Video playback** is the default for new profiles. **Single frame** prefers a readable embedded cover and otherwise uses the host's thumbnail policy. The standalone viewer samples at 20% of the duration. **Frame sequence (scrollable)** samples up to 600 positions. Saving updates open video previews and applies to future selections. Existing saved choices are kept.

In Winix Explorer, these controls live on the fifth **Winix Preview** page of **Configure Winix Explorer…**, with a document-and-eye icon. The preview toolbar's **Settings** button opens that page directly, reusing an already open application settings window and preserving its draft. **Apply** saves and updates open previews; **OK** also closes the window. **Cancel** discards edits since the last Apply. **Defaults** stages the default values until Apply or OK. The standalone viewer keeps its own settings dialog, using the same form and preferences. If Winix Preview is not installed, the application settings retain their original pages.

Use the play button or click the preview to play or pause. The seek bar is enabled when the media has a known duration and supports seeking. **Media autoplay** is off by default. Enabling **Start on selection** starts audio files and videos in playback mode as soon as their preview opens. Playback stops when the selection changes or the preview is hidden.

Preferences belong to Winix Preview rather than a particular file manager. On Linux they are saved in `$XDG_CONFIG_HOME/Winix/Preview.ini` (normally `~/.config/Winix/Preview.ini`). Hosts using the same configuration environment share them. The development Winix Explorer launcher intentionally uses its own profile, so its preferences are separate from the normal desktop profile.

**Maximum preview file size** applies to local and network files. It defaults to **1 GiB** and offers eight settings from **64 MiB** to **8 GiB**. Saving reopens the selected preview with the new limit. Some formats have lower limits. Automatic network downloads use the smaller of the selected limit and **128 MiB**.

Under **Image background**, enable **Use a solid color** to place white, black or a custom color behind transparent image areas. It is disabled by default, so the application background shows through. Saving repaints open image previews immediately and remembers the color even when the option is disabled. This setting applies to standalone images decoded by Qt or ImageMagick; document pages, comics and video keep their existing backgrounds. Image files and their alpha channels are unchanged.

Under **Excel background**, **Use a white sheet** is enabled by default. The white surface shows through unfilled cells. The preview uses the workbook's available cell colors and the light-sheet text color for automatic text. Turn the option off to use the application's appearance. Changes apply immediately to open Excel previews.

Setting explanations are available through the small contextual-help buttons beside their controls. Hover to read a tooltip, or click or use the keyboard to open the explanation. Settings labels share a common leading edge and use semibold text.

Run the capability command to inspect the actual decoder declarations on a particular machine. The report distinguishes available library capabilities from per-file successful decoding. Run these examples from the repository root after [building and installing Winix Preview](#build-on-debian-13).

```sh
winixpreview_build_dir="${WINIXPREVIEW_BUILD_DIR:-$PWD/work/build}"
winixpreview_install_dir="${WINIXPREVIEW_INSTALL_DIR:-$PWD/work/install}"
"$winixpreview_install_dir/bin/winixpreview-inspect" --capabilities
"$winixpreview_install_dir/bin/winixpreview-inspect" example.jsx
"$winixpreview_install_dir/bin/winixpreview-inspect" --page 4 --output "$winixpreview_build_dir/page.png" document.pdf
"$winixpreview_install_dir/bin/winixpreview-inspect" --sheet 1 --row 64 workbook.xlsx
"$winixpreview_install_dir/bin/winixpreview-inspect" --video-preview single-frame --page 0 \
  --output "$winixpreview_build_dir/frame.png" video.mp4
"$winixpreview_install_dir/bin/winixpreview" example.jsx
```

`./run-viewer.sh` uses the same default install directory. Set `WINIXPREVIEW_INSTALL_DIR` to point it at another install prefix.

## Build on Debian 13

Run the following commands from the repository root. They use `work/build/` for generated files and `work/install/` for the installed programs and libraries. Git ignores `work/`. Set `WINIXPREVIEW_BUILD_DIR` or `WINIXPREVIEW_INSTALL_DIR` to use different absolute paths.

Install Rust 1.91 or newer with Cargo on `PATH` to build the Word and Excel backends. Debian 13's base Rust package is older. Use a suitable version from `trixie-backports` or Rustup. Word also uses the Fontconfig development files and the installed font catalog. Use `-DWINIXPREVIEW_WITH_DOCBOSS=OFF` and `-DWINIXPREVIEW_WITH_CALAMINE=OFF` to disable these backends and build without Rust.

The PowerPoint renderer uses `esbuild` at build time and `libqt6svg6` at runtime. The worker contains QuickJS and the JavaScript bundle. Use `-DWINIXPREVIEW_WITH_POWERPOINT=OFF` to omit it. A fresh source build fetches the pinned sources for the enabled Office backends and any missing locked Cargo dependencies.

```sh
sudo apt install build-essential cmake qt6-base-dev qt6-multimedia-dev qt6-svg-dev esbuild libpoppler-qt6-dev \
  libkf6syntaxhighlighting-dev libkf6widgetsaddons-dev libkf6kio-dev libarchive-dev libseccomp-dev \
  libavformat-dev libavcodec-dev libavutil-dev libswscale-dev libswresample-dev libmagickwand-dev \
  libfontconfig-dev patch ca-certificates meson ninja-build libcap-dev libselinux1-dev dbus-user-session python3 ffmpeg
winixpreview_build_dir="${WINIXPREVIEW_BUILD_DIR:-$PWD/work/build}"
winixpreview_install_dir="${WINIXPREVIEW_INSTALL_DIR:-$PWD/work/install}"
cmake -S . -B "$winixpreview_build_dir" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$winixpreview_install_dir"
cmake --build "$winixpreview_build_dir" --parallel 2
ctest --test-dir "$winixpreview_build_dir" --output-on-failure
cmake --install "$winixpreview_build_dir"
```

The build includes the checksum-pinned Bubblewrap 0.13.1 source and installs a private sandbox helper beside the worker. It never selects `bwrap` from PATH. See [the sandbox dependency guide](../docs/bundled-bubblewrap.md) for policy installation and updates. The full test suite requires a working systemd user manager, delegated memory/CPU/process cgroup controllers and working unprivileged user namespaces. ImageMagick's `magick` command, DejaVu Sans and the relevant Qt image plugins enable the corresponding test cases. Run `ctest --test-dir "$winixpreview_build_dir" -R '^(protocol|settings)$' --output-on-failure` on a build-only machine. Runtime operations report a failure when the required sandbox cannot start. [Validation instructions](docs/validation.md#reproduction)

`-DWINIXPREVIEW_WITH_MAGICK=OFF` builds with the Qt image readers alone and removes the ImageMagick development dependency.

Install `kio-extras` at runtime for SMB and SFTP URLs and `kio-fuse` with its default FileJob I/O enabled for reading remote PDF and MP4 files on demand. Use `-DWINIXPREVIEW_WITH_KIO=OFF` to build without KIO URL handling. System-mounted shares are also accessible as local paths.

For additional Qt image readers, install `qt6-image-formats-plugins` and `kimageformat6-plugins`. Install `qt6-svg-plugins` to preview standalone SVG and SVGZ files. SVG previews render directly at the requested display resolution within the preview limits. Small raster images keep their native pixels by default.

For EPS preview, install `libgs-dev` before configuring the build and `libgs10` on the runtime system. The worker loads Ghostscript 10 only for EPS or when checking capabilities. Set `-DWINIXPREVIEW_WITH_GHOSTSCRIPT=OFF` to omit that support.

## File-manager integration

Qt hosts link `WinixPreview::Widgets` and pass a selected file URL to `WinixPreview::PreviewWidget::setUrl()`. Hiding the widget cancels its worker, and showing it reloads the selected file. Non-Qt hosts can use the inspection CLI for bounded content retrieval or build a host around the protocol and launcher described in the architecture document.

The optional Winix Explorer plugin adds **Quick Preview** on **F8** and to the Panels menu. F11 retains its existing action. Install or remove the plugin without rebuilding the host. The host is based on Debian 13's KDE Dolphin 25.04.3 sources; Winix Preview uses its own library, worker and plugin identities.

### Development launcher

Winix Explorer uses the optional Winix Preview plugin from this tree. Build it against the installed Winix Preview libraries, then start the host with the project launcher. [Winix Explorer integration](integrations/winixexplorer/README.md)

### Network previews

Select a file in an `smb://` or `sftp://` location and open Quick Preview. The standalone viewer also accepts these URLs as arguments. The widget downloads small files into a private temporary snapshot. PDF and MP4 files that would take longer to download can be read on demand through KIO Fuse. If a file within the download limit needs a longer transfer, choose **Download for Preview**. Changing the selected file or hiding Quick Preview cancels the transfer. [Network preview checks](docs/validation.md#network-preview)

- [Winix Explorer plugin](integrations/winixexplorer/README.md)
- [Architecture and protocol](docs/architecture.md)
- [Backend contribution guide](docs/backends.md)
- [Security model and limits](SECURITY.md)
- [Format coverage and known limitations](docs/formats.md)
- [Development roadmap](docs/roadmap.md)
- [Development log](docs/development-log.md)
- [Validation record](docs/validation.md)

## License and provenance

Winix Preview's original code is GPL-3.0-or-later. The Winix Explorer integration patch applies to GPL-2.0-or-later upstream code. The standalone project links distribution-provided Qt, KDE SyntaxHighlighting and WidgetsAddons, Poppler, libarchive, libseccomp and FFmpeg libraries. Combined Explorer DEB/RPM packages instead provide the private FFmpeg decode runtime and its corresponding source described in the [package guide](../docs/packaging.md#runtime-contents-and-dependencies); the other listed libraries remain distribution-managed. SageThumbs was studied as a format-discovery reference. Its GFL DLLs and Windows extension code are outside this repository.

The Word renderer links [DocBoss 0.2.1](https://github.com/4thel00z/docboss/releases/tag/v0.2.1) under the MIT option of its `MIT OR Apache-2.0` license.

The Excel reader links [Calamine 0.38.0](https://crates.io/crates/calamine/0.38.0) under the MIT license.

PowerPoint previews use [Web-PPT 0.8.0](https://github.com/unstone/web-ppt), [fflate 0.8.3](https://github.com/101arrowz/fflate) and [QuickJS-ng 0.18.0](https://github.com/quickjs-ng/quickjs/releases/tag/v0.18.0), all under the MIT license.

The optional additional image module links ImageMagick 7 Q16. Its advertised coders are included in the capability report. The reference study used [SageThumbs original source](https://github.com/raspopov/SageThumbs/tree/2a6823ae885fc27ebbf8df8510ec7a5157480027) and the [author's format list](https://www.cherubicsoft.com/projects/sagethumbs/formats/).

The Winix Explorer adapter resolves the enabled thumbnail provider for each file. The worker follows the supported selection policies and renders the chosen frame from the original video. Older cached icons and differences between decoders can still affect visual matching. The policy references are [KDE FFmpegThumbs 25.04](https://github.com/KDE/ffmpegthumbs/blob/v25.04.0/ffmpegthumbnailer.cpp) and [GNOME Totem 43.2](https://github.com/GNOME/totem/blob/43.2/src/totem-video-thumbnailer.c#L545).

## Shared Experience appearance

The hosted widgets inherit Explorer's application colors. The standalone executable can use the optional `ExperienceColors::Runtime` SDK; configure with `ExperienceColors_DIR` after building/installing Experience. It then shares the **Dark** (default) / **System** choice with Explorer and Copy and follows changes in an already-open window. Without the SDK it retains native System appearance. Formatted Markdown displays as selectable, copyable text with headings, emphasis, lists and tables. It wraps to the pane width, blends into the window background and follows live theme colors for text, links, code shading and tables. Markdown markers remain in the optional Source view. Source images, other document-page backgrounds and spreadsheet content keep their own preview preferences and formatting. See [the shared appearance guide](../docs/interface-colors.md).
