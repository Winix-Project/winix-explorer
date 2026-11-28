# Unified release workflow

`python3 tools/release.py` freezes the checked source, prepares disposable Debian 13 amd64 build/runtime filesystems, builds the full package, runs the required checks and saves a verified bundle. Package installation/removal happens inside those filesystems. The command does not upload anything.

## Release identity

The **first release entry** in [AppStream](../changes/additions/packaging/debian/org.winix.Explorer.metainfo.xml) owns the application/package version and release date. Add a new first entry and update the changelog for a new version. The host CMake project and Debian builder read the same metadata; the pinned KDE base retains its independent version. Optional `--version` asserts this identity and rejects a different value. The current 0.1.0 entry is a development/Beta channel dated 2026-11-28; the Debian builder encodes it as `0.1.0~beta`. Historical reports retain their original artifact identities. A declared date does not mean that publication or validation has completed.

The [release policy](../tools/release-policy.json) defines the target, required CTest suites, runtime test dependencies and session checks. Local release runs and the GitHub workflow share its currently 31-suite matrix through [release-checks.py](../tools/release-checks.py).

## First setup

Use a Debian 13 amd64 host and run the workflow as an ordinary desktop user. Install the host prerequisites once:

```sh
sudo apt install python3 git binutils bubblewrap fakeroot mmdebstrap uidmap
```

The default bootstrap uses `mmdebstrap --mode=unshare --skip=output/dev` and Debian's authenticated package repositories. That mode needs working subordinate UID/GID mappings for the current user. An alternative is an independently verified Debian 13 base filesystem tarball:

```sh
python3 tools/release.py --base-rootfs /path/to/debian13-base.tar.xz --base-sha256 BASE_SHA256
```

Use the archive's actual SHA-256 in place of `BASE_SHA256`. The archive is verified before extraction; extraction contains chroot-absolute symlinks within the disposable root and rejects escapes and device entries. A verified base is cached under ignored `work/release-cache/`, so subsequent runs can use the single default command. The cache is verified again before reuse. Build and runtime dependencies are installed automatically into separate fresh filesystems; the dependency versions and base checksum are recorded.

No privileged package operation is run on the host. The workflow uses Bubblewrap, a minimal `/dev`, private `/tmp` and `/run`, a synthetic test user and private settings. Debian service startup is disabled during dependency installation. Preview sandbox checks retain the real systemd user manager; native startup receives only the Wayland socket. The source snapshot is mounted read-only during builds and its digests are checked again before approval.

## Build and validate

Inspect the selected identity, policy and prerequisites without starting a build:

```sh
python3 tools/release.py --plan
```

Then, from a real Wayland/systemd user session:

```sh
python3 tools/release.py --jobs 3
```

The default `desktop` profile requires:

1. Public-source validation and an immutable checked source archive.
2. Pinned host reconstruction and Rust bootstrap, plus Python tool regressions.
3. Full package build with component test executables.
4. Archive version/date, architecture, author/license/description, ownership, permissions, links, MD5/SHA-256 manifests and runtime plugin dependencies.
5. The required CTest matrix, using plugins extracted from the exact package.
6. Runtime install, library/addon startup checks and installed GTK/Qt chooser activation in an isolated Xvfb session.
7. Native Wayland startup and all packaged Preview integration tests through the real sandbox.
8. Reinstall, remove, replace the legacy `winixexplorer` fixture with `winix-explorer`, and purge, preserving synthetic user preferences and stock Dolphin-data files. The rename test checks shared-file ownership, the complete installed payload and the public command. Removal and purge each start with an installed package.

Each stage prints its status. Detailed command output is under the run's `logs/`; `report.json` records progress and failures, and `state.json` holds checkpoints. Missing required suites and required chooser/Preview cases that skip or report no tests fail validation. Only case skips named in the policy are accepted within the CTest matrix, with each name and reason recorded. These cover subprocess-only persistence helpers and a filesystem-capability case; any unlisted skip fails validation.

## Reuse a local build cache in a new run

After a source or packaging correction, a new run can clone compatible build
material without changing the previous approved bundle:

```sh
python3 -B tools/release.py --build-cache-from work/release-runs/PREVIOUS_RUN --jobs 3
```

The previous run must have a successful build, the same verified base and the
same environment/dependency/Rust recipes. The workflow copies its build filesystem,
CMake build directories and reconstructed host into independent directories;
source snapshots, runtime filesystems, test results and approval are never copied.
It refreshes build dependencies, reconstructs the current checked source, preserves
only byte-identical host file timestamps, and lets CMake rebuild affected targets.
A fresh minimum runtime filesystem and every mandatory check are still required.
The cache origin and reused recipes are recorded. The original bundle/cache remain
unchanged. Omit the option for a cold build; resume recovers the chosen cache origin.

## Resume a run

Use the work directory printed by the command:

```sh
python3 tools/release.py --work-dir work/release-runs/RUN_DIRECTORY --resume
```

The original profile/output directory and base identity are recovered automatically. A different requested base checksum requires a new run. Completed stages are reused only when their recorded outputs still match their hashes and the source/identity/profile are unchanged. Failed stages run again; CMake's existing build directory permits incremental rebuilding. Installation state is reconciled before runtime checks. Changing source files requires a new run or an explicit source refresh, preventing old test results from approving different code. An interrupted final bundle copy can be recovered from its recorded commit intent.

After fixing source following a failed run, explicitly refresh it:

```sh
python3 tools/release.py --work-dir work/release-runs/RUN_DIRECTORY --resume --refresh-source
```

This archives the failed attempt's reports/logs, creates a new checked source export, invalidates build/test approval and reruns the checks. CMake's incremental cache is retained; only byte-identical reconstructed files keep their original modification times. A compatible build environment and pinned Rust toolchain may be reused after input comparison. The runtime filesystem is always recreated. Approved/pending output bundles cannot be refreshed.

The package builder reads its default maintainer name and permanent product description from canonical AppStream metadata. It honors `DEBFULLNAME` and `DEBEMAIL` supplied before the first run. These values are checkpointed and recovered on resume; changing them requires a new run.

## Results and CI coverage

A successful desktop run saves its bundle in `work/releases/VERSION/`, or the chosen `--output-dir`. Existing output directories are refused. Checks run in the private work directory before the final bundle is copied into place. The bundle contains the Debian package/build receipt, matching source archive, frozen source inputs, Office Cargo lock, environment versions, release report, manifest and `SHA256SUMS`.

```sh
cd work/releases/VERSION
sha256sum -c SHA256SUMS
```

For a headless build machine:

```sh
python3 tools/release.py --profile ci
```

This profile runs the build, archive, matrix, installation and GTK/Qt chooser checks. It explicitly marks native Wayland and real-session Preview integration as skipped. Its bundle goes to `work/candidates/VERSION/` and reports `ready_for_release: false`; passing CI does not certify the desktop checks. Both profiles record other optional coverage, including live network fixtures, privileged devices, interactive file operations, browser/Virtual Machine Manager fixtures and other platforms.

The [GitHub workflow](../.github/workflows/build.yml) already provides a disposable Debian container. It uses the same builder, identity, archive inspector, test policy and installed checker within that container, without nested desktop-session checks. Hosted execution must be observed separately from local validation.

This workflow makes the procedure repeatable and records its inputs. It does not claim byte-identical binaries across different toolchains, dependency versions or build environments. See [release preparation](releasing.md) for publication and licensing requirements.
