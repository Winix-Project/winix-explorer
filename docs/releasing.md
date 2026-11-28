# Preparing a public source or binary release

Use the [unified release workflow](release-workflow.md) for local build, test and package approval. Its first AppStream release entry provides one version/date authority, and its checked bundle records required checks, optional gaps, source inputs and digests. The desktop profile requires real-session checks; the CI profile remains a candidate. Publication remains a separate operation.

## Source publication

Explicit local-preparation instructions permit checked source copies and local
Git commits for review. They do not permit remote repository creation, a push or
a public release. Preserve the development checkout and prepare the first commit
in a fresh checked copy; upload remains a separate owner instruction.

1. Run publication checks and tool tests, then verify fresh host reconstruction and the affected builds.
2. Review the exact proposed Git file list. Historical evidence, local profiles and unreviewed captures must remain ignored.
3. Export a new source tree with `python3 tools/prepare-public-source.py --output work/public/WinixExplorer --archive work/public/winix-explorer-source.tar.xz --git`. The exporter refuses existing destinations and copies only checked files. It creates no commit, remote repository or upload.
4. Inspect the exported files, manifest and license notices. Use the assigned `Winix-Project/winix-explorer` repository, checking its existence before creating anything. Enable private vulnerability reporting and review Actions/branch-protection settings on the actual repository. The approved homepage is `https://github.com/Winix-Project`; the separate source and issue URLs identify this repository. Contact is `abrt2551@gmail.com`. Keep these values consistent with AppStream.
5. Commit and publish the reviewed source tree, then inspect the first hosted CI results before advertising a tested revision.

## Binary release

Use **0.1.0 Beta / experimental** for the first public release. The development
AppStream date is 2026-11-28. Older local “official” labels do not constitute
earlier public releases; preserve their original artifact receipts. The Debian
workflow and Fedora baseline builder have separate target verification. Do not
reuse the historical Ubuntu/Fedora candidate results as approval of new packages.
The [current final Beta receipt](release-validation-20261128.md) records the exact
accepted installer hashes and completed checks.

Record the source revision, target architecture/distribution, dependency versions, build commands, package digest and exact validation results. Complete clean desktop install/upgrade/removal, native display, sandbox, network-fixture and applicable storage checks. Preserve upstream source and license obligations for every included component. Update [CHANGELOG](../CHANGELOG.md) and do not claim results that were skipped or not run.

Confirm installation starts with no default-manager, Meta+E or chooser routing enabled; then verify opt-in activation and reversal from Winix → General. Exercise compatible browser upload/save prompts, the installed provider's shared Explorer interface and the optional Virtual Machine Manager launcher. Check that disabling restores owned settings without replacing later user edits. Use the [integration testing scope](testing.md#desktop-defaults-and-file-dialog-integration) and record which checks were run against the exact archive.

Use only the reviewed README screenshots whose exact digests appear in the artwork registry. Additional captures require their own privacy review; prefer synthetic data and neutral names. Do not reuse historical workstation captures without that review. See [the screenshot policy](privacy.md).
