# Repository content and publication

This policy separates the maintained public source from local development state and release artifacts. It applies to the proposed `Winix-Project/winix-explorer` repository. Preparing files locally does not publish them.

## What belongs in Git

| Material | Purpose |
| --- | --- |
| Root README, feature guide, changelog and contribution/security guidance | Current product description, Beta status and contributor entry points |
| `changes/additions/` and `changes/patches/winixexplorer-host.patch.xz` | Readable Winix additions and the reproducible Dolphin host changes |
| `context-menu/`, `ribbon/`, `this-pc/`, `explorer-experience/`, `winixpreview/` | Maintained components, tests and empty document templates |
| `tools/`, `tests/`, `packaging/` | Build, reconstruction, verification and packaging recipes |
| `docs/` and `docs/validation/` | Maintained guidance, English development history and reviewed, dated validation summaries |
| `LICENSE`, `LICENSES/` and component notices | Original licensing and attribution |
| `.github/`, `.gitignore` and `.gitattributes` | CI, issue/PR templates and file policy |
| Explicitly reviewed branding and vendored source | Approved assets and the checksum-pinned Bubblewrap source archive |
| `docs/images/screenshots/` | Eight founder-supplied README screenshots, reviewed and pinned by content digest |

The three empty Office templates are product resources. Historical user documents and unreviewed media are excluded. The pinned Bubblewrap archive and compressed host patch are intentional source inputs; do not use a blanket archive exclusion that breaks reconstruction.

## What stays on the development machine

- `AGENTS.md`, `AGENTS.override.md` and case variants at any depth: local agent instructions.
- `work/`: reconstructed sources, build/staging trees, downloaded dependencies, Rust toolchains, QA environments, raw logs, reports and before-copies.
- Local build/install directories, compiler outputs, editor caches and Python caches.
- Credentials, environment files, private keys, desktop profiles and operation logs.
- VM disks, installation images and generated DEB/RPM packages.
- Historical screenshots, captures, archived artwork and machine-specific evidence.
- `README.old.md` and `features.full.md`: superseded local editorial references.
- The historical Word command review, which remains local and is not inspected by publication tools.

These exclusions preserve the local files. Adding an ignore rule does not delete a file and does not remove an already tracked file from Git.

## What accompanies a release separately

A reviewed release bundle contains the exact DEB/RPM, its corresponding source, pinned build inputs, required notices, SHA-256 checksums and validation receipts. Generated binaries belong in the release distribution, rather than the source commit. Detailed private QA logs remain local; publish only reviewed summaries. Additional screenshots require a separate privacy review; prefer synthetic data and neutral names. The eight current README captures are the explicit reviewed exception described in the privacy guide.

## How the boundary is enforced

`.gitignore` controls ordinary Git discovery. `tools/public_source.py` independently rejects local-only paths even if accidentally tracked or force-added. `tools/check-public-source.py` checks that exact candidate list for private paths, common credential patterns, unexpected binaries/media, approved asset digests and local Markdown links.

`.github/` contains GitHub configuration and is itself public. It does not exclude files from Git. `.gitattributes` sets source text/binary handling and excludes named local development material from an eventual `git archive`; it does not replace the publication checker.

Run from the root:

```sh
python3 -B tools/check-public-source.py --json work/public-review/check.json
python3 -B -m unittest discover -s tests -v
git ls-files --cached --others --exclude-standard
git ls-files -ci --exclude-standard
```

The final command must produce no paths: ignore rules do not protect files already in the index. Review the file list and content before creating an export. The inventory includes new untracked public files, so it can differ from the current Git index; do not assume an old staged snapshot contains the latest changes.

After the founder has read and approved the prepared source, use the [publication workflow](releasing.md) to export into a fresh directory. Exporting copies checked files; it creates no commit or upload unless a separate later action does so. Review the resulting manifest and the first hosted CI run before announcing a release.

## Historical records and current claims

Older logs and JSON receipts retain the wording, versions, dates and hashes of the artifacts actually tested. They are historical evidence, including earlier local “official” designations that the first-public-Beta decision supersedes. Consult the current README and latest project decisions for present status. Do not rename immutable package identities or rewrite their hashes to make them look like new releases.

Local preparation explicitly requested by the founder may create fresh checked
review copies, initial local commits and curated release attachments. Preserve
the original development index. Preparing those local artifacts does not create
a remote, publish a release or authorize a push.

Agent instruction files remain in local working directories after being removed from the public index. Ignore rules, export-ignore attributes and the independent name-based source guard prevent future publication, including accidentally force-added copies. This policy applies to current source and future exports; earlier commits, published release tags and existing release archives retain their historical contents.
