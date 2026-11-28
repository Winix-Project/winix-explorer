# Security model

Winix Preview processes potentially malformed documents. Its trusted boundary includes the kernel, systemd user manager, Bubblewrap, the launcher, Qt UI code and installed system libraries. For network URLs, the host also relies on the user's KDE I/O workers and KIO Fuse. The worker and its results are treated as potentially faulty.

## Isolation

The launcher opens a readable regular file with `O_RDONLY`, `O_CLOEXEC` and `O_NONBLOCK`, checks its type and size with `fstat`, and passes a pinned descriptor to Bubblewrap. The worker sees it at `/input/document` through a read-only bind. Symlinks selected by the user resolve to the readable regular file they identify.

The widget acquires selected SMB and SFTP files outside the sandbox. KIO can resolve the account for the selected address. The widget rejects redirects that change the scheme, host, port, or file. It enforces the byte limit as chunks arrive and cancels when the selection changes or the widget is hidden. A completed snapshot is reopened with `O_NOFOLLOW` and checked against the original device and inode before passing its read-only descriptor to the sandbox. Its private directory entry is removed after the worker handshake confirms that the bind succeeded. An incomplete snapshot is discarded on cancellation or failure.

For on-demand reads, the launcher passes a single regular file from the desktop's network filesystem using the same read-only bind. The worker receives neither the URL nor the desktop session sockets. The launcher checks the configured input size and the worker validates the limit and checks the input again before dispatching to a parser. Every input shares an 8 GiB absolute ceiling. Memory, CPU, task, pixel and IPC limits are shared with local files.

The namespace exposes `/usr` read-only for installed code, fonts and libraries. It also exposes the font configuration, the system's `/var/cache/fontconfig` cache when present, and library-alternative symlinks needed by distribution graphics packages, all read-only. Reusing the system font cache avoids rescanning installed fonts for every preview. It creates private `/proc`, `/dev` and a 64 MiB temporary filesystem. The user's home, desktop-session sockets and normal runtime directory are absent. Environment variables are cleared before the worker starts with Qt's offscreen platform.

When available, the distribution's ImageMagick policy directory is mounted read-only. The additional image backend also sets its own memory, disk-cache, thread and dimension limits. Its external delegates remain subject to the worker's syscall restrictions.

After Qt initializes, the worker installs a seccomp filter denying process execution, network/socket operations, namespace changes, mount operations, ptrace, process-memory access, BPF, keyring operations and io_uring setup. The kernel must apply the filter to all existing worker threads. Before sending its protocol handshake, the worker also verifies that an IPv4 socket call receives `EPERM`. Installed image readers that need external helper programs can therefore fail even when their format key is advertised.

The optional EPS backend loads the distribution's Ghostscript 10 library after seccomp is active. Its interpreter runs with SAFER, a fixed raster geometry and an explicit input and output path. It receives the pinned input and a private output file on the worker's temporary filesystem. The worker validates the output size and dimensions before reading the raster. The same filesystem, execution, network and process resource limits apply to this backend.

The Word backend calls DocBoss after seccomp is active. It reads the pinned input up to 128 MiB, accepts up to 10,000 laid-out pages, and checks each raster against the shared image limits. The renderer reads document content and fonts without executing macros.

The Excel backend runs Calamine on the pinned input after seccomp is active. XLSX and XLS inputs are capped at 128 MiB and 64 MiB respectively. It returns plain cell text and basic style data without evaluating formulas, executing macros or following workbook links. The host verifies cell coordinates, string lengths, style flags and colors before displaying them.

The PowerPoint backend privately maps the pinned input and runs the bundled Web-PPT parser inside QuickJS after seccomp is active. QuickJS exposes bounded text and image conversion callbacks and has no OS or standard-library modules. Its heap is limited to 176 MiB and its JavaScript execution deadline is five seconds per request. Before handing SVG to Qt, the worker checks its structure and restricts image references to embedded PNG and JPEG data. The preview draws static slides and leaves presentation macros unexecuted.

A systemd user scope enforces a 512 MiB memory limit with swap disabled, a 32-task limit and a one-CPU quota for the complete process tree. Host-side startup and per-operation watchdogs bound wall time. Missing sandbox or resource-scope support produces a preview error. Worker failure does not trigger an in-process parser fallback.

## Data limits

| Resource | Initial limit |
| --- | --- |
| Input file from disk, direct network reads or explicitly requested network downloads | 64 MiB to 8 GiB, default 1 GiB |
| Automatic temporary network download | The smaller of 128 MiB and the configured input limit |
| IPC JSON header | 64 KiB |
| IPC binary payload | 16 MiB per frame; consecutive frames may arrive in a single read |
| Rendered page | At most 4,194,304 RGBA pixels (16 MiB), at most 8192 pixels per edge |
| Qt image resampling intermediate | At most 16,777,216 pixels (64 MiB) when requesting decoder scaling |
| Qt image allocation | 192 MiB scoped to all standalone Qt image reads, including PSD; 96 MiB outside that scope for embedded images such as comic pages and media covers |
| SVG rendering | SVG and SVGZ files over 512 KiB render at up to 768 pixels on the longest edge |
| Cached page images | At most 48 MiB of pixel buffers and 128 entries |
| Text block | 128 KiB of source bytes, plus Unicode-boundary adjustment |
| Excel grid | Up to 512 visible sheets, 32 rows by 16 columns and 2 MiB per response, 512 UTF-8 bytes per cell |
| Formatted Markdown input | 2 MiB |
| Markdown text model | 8 MiB JSON payload; 2 MiB text; 16,384 blocks/lines; 65,536 runs; 32,768 UTF-16 characters per block; 4,096 table cells; 64 columns; eight indentation levels |
| Font file | 32 MiB |
| Archive listing | 10,000 entries and approximately 1 MiB of text |
| Comic page | 32 MiB of expanded entry data |
| Embedded media cover | 32 MiB of encoded data per candidate; retained pixels use the shared render budget |
| EPUB package/chapter | 1 MiB each, up to 1000 chapters |
| Video preview | One sampled image, up to 600 sampled positions, or playback |
| Playback video | At most 921,600 RGBA pixels per frame, at most 1280 pixels per edge, up to eight queued frames |
| Playback audio | Stereo signed 16-bit PCM at 48 kHz, at most one second per response |

Archive paths are displayed or used as names for reading entries in memory. They are never extracted to the host filesystem. Markdown and EPUB resource loading returns empty results, preventing embedded links from reading additional files. Source text is displayed without executing the language it contains.

Formatted Markdown parsing remains inside the worker. The host validates a versioned text model against aggregate budgets, exact keys, bounded integers and a closed set of formatting flags before rendering it in a read-only text control. It inserts text and constructed formats directly, without parsing file-derived HTML or Markdown. The model carries no image sources, resource URLs, arbitrary fonts or Qt object properties. Images become alternative text and link labels have no automatic activation. The display document also denies resource loading. Model-limit fallback uses the worker's existing plain-text backend. Qt text layout and painting now render the formatted document in the host and remain part of its trusted boundary; parser isolation does not eliminate renderer vulnerabilities.

Engine preferences are read and saved by the host-side core under Winix Preview's own configuration namespace. The worker receives a validated options snapshot through its bounded protocol. It receives no configuration-file access. Video mode selection changes presentation within the same sandbox, input paths, resource limits and deadlines. Covers are decoded inside the worker with the existing Qt allocation guard, pixel budget and watchdog. During playback the worker decodes the pinned input and returns checked raw frames and PCM blocks. The host writes PCM to Qt's audio output. The worker has no access to the audio server.

## Operational scope

Preview builds and installs its own checksum-pinned Bubblewrap 0.13.1 helper beside the worker, with SELinux support enabled. It does not select a system/PATH fallback. An incomplete runtime fails closed. The Debian package owns a path-specific AppArmor policy for the installed helper; it does not disable global namespace restrictions. The runtime assumes a merged `/usr` Linux distribution and a working systemd user manager with delegated CPU, memory and task controllers. Debian 13 is the first tested target. The network transfer allows 30 seconds for automatic source acquisition, up to 10 minutes for explicit downloads and 8 seconds without data during a transfer. A direct network file receives up to 20 seconds per worker request. Temporary snapshots are scoped to the selection.

The kernel remains part of the trust boundary. Distribution security updates remain necessary. The current implementation has automated regression coverage. An independent security audit remains future work. Text shaping and bounded syntax highlighting still execute in the host UI process.

## Reporting

For a security report, provide the affected version, distribution, backend, reproduction steps and a minimal non-sensitive fixture when possible. Once a public repository has a private vulnerability-reporting channel, use that channel before posting exploit details in public issues.

## Distribution review snapshot

The [public testing guide](../docs/testing.md) records installed dependency versions, Debian tracker references and unresolved distribution issues. Successful sandbox and parser regression tests do not certify those dependencies free of vulnerabilities. Keep the distribution security repositories current; review backported fixes by Debian package version rather than upstream version strings alone. The private Bubblewrap copy is updated through Winix releases; maintainers must track upstream advisories and ship its fixes promptly. See [the dependency guide](../docs/bundled-bubblewrap.md).
