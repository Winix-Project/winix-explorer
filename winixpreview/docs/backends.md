# Adding a backend

Implement `Backend::open()` and `Backend::handle()` in `src/worker`. For text, return `kind=text` with a bounded block count. For rendered pages, return `kind=pages` with the page count and initial dimensions. For spreadsheets, return `kind=spreadsheet` with visible worksheet names. Media playback also advertises playback metadata and implements seek and read requests. The shared widget consumes these replies through [protocol version 1](architecture.md#protocol-version-1).

Expose a `BackendDescriptor` and register it in `backendRegistry()`. The worker opens the first matching backend and returns that backend's result. Place specific formats such as ZIP-based Office documents before generic archive, text and hexadecimal handlers. The descriptor contains an identifier, advertised MIME families, a matching function and a factory. Use MIME and filename hints with content checks to avoid claiming unrelated files.

Prefer a maintained distribution library and use its format-discovery API when available. A new backend should preserve the shared limits and request deadlines, deny external resources, and return a useful error on encrypted or damaged inputs. Add code in a separate module once it requires a distinct library or container-handling policy.

Each backend contribution should include the following evidence.

1. A representative successful preview through `winixpreview-inspect`, including navigation beyond the first page or block when the backend exposes more than one.
2. A damaged, oversized or otherwise unsupported fixture with a controlled failure.
3. A capability declaration that describes its actual preview mode.
4. Any new dependency, license requirement or resource allowance in the documentation.

Keep backend-specific parsing inside the worker. A request to grant network, desktop sockets, additional files or external processes changes the security model and needs a documented design review before implementation.

Formatted Markdown also advertises `formattedTextVersion` and supplies a strictly validated text model through `markdown-document`; it retains page renders for existing CLI clients. Keep parser work in the worker and send only the documented model fields to `MarkdownView`. A new formatting feature must extend the versioned decoder, structure budgets and adversarial model tests before a widget consumes it.
