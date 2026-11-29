# Winix Explorer 0.1.0 Beta — final package validation

Recorded: 2026-11-28, Africa/Tunis. These are completed local release results bound to the exact installer bytes below. Publication preparation cross-checked their existing receipts; it did not repeat the native tests. No hosted CI success or public upload is claimed.

## Accepted installers

GitHub download filename: `winix-explorer_0.1.0.beta_amd64.deb`. The local validation artifact was named `winix-explorer_0.1.0~beta_amd64.deb`; the public attachment has identical bytes and SHA-256. Its internal Debian package version remains `0.1.0~beta`.

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| `winix-explorer_0.1.0.beta_amd64.deb` | 23048616 | `0a90f799e21921a74fb80fb75226ed76ca0c78c45687c3b48b10485b97518462` |
| `winix-explorer-0.1.0-0.1.beta.x86_64.rpm` | 24140838 | `7aa748093a223f08424ecf91c5788c72ff973f5cebfc9e2a577e56fde7fd94c7` |

Both installers use the **winix-explorer** public package/command and display **0.1.0 Beta**. Canonical descriptions, JokanderX identity/contact, project URLs and original upstream credits were checked separately from older engineering artifacts.

## Build and required release gates

The DEB was built by the maintained `tools/release.py` desktop workflow from sealed checked source. Its final report has `ready_for_release: true`; all nineteen required gates passed: source, tool tests, environment setup, reconstruction/Rust, application build, archive/matrix, installation/chooser/startup, sandbox/native Wayland and package transition/reinstall/remove/purge.

The same production source was also built in the Fedora 41 baseline SDK for the shared RPM. Its release task recorded a complete application/Preview build and 31 source-test groups. Matching source, native input provenance, recipes, environment inventories and original notices remain associated with the installer hashes.

## Installed compatibility

| System | Package | Preview integration | Native GUI/Wayland and lifecycle |
| --- | --- | --- | --- |
| Debian 13 | DEB | 40 passed, 0 skipped | Passed |
| Ubuntu 25.04 | DEB | 40 passed, 0 skipped | Passed |
| Ubuntu 25.10 | DEB | 40 passed, 0 skipped | Passed |
| Ubuntu 26.04 | DEB | 40 passed, 0 skipped | Passed |
| Ubuntu 26.10 | DEB | 40 passed, 0 skipped | Passed |
| Fedora 41 | RPM | 40 passed, 0 skipped | Passed |
| Fedora 42 | RPM | 40 passed, 0 skipped | Passed |
| Fedora 43 | RPM | 40 passed, 0 skipped | Passed |
| Fedora 44 | RPM | 40 passed, 0 skipped | Passed |
| Fedora 45 | RPM | 40 passed, 0 skipped | Passed |

One identical DEB passed all five Debian/Ubuntu targets; one identical RPM passed all five Fedora targets. Each state passed product metadata, installed startup, owned-file verification, real GUI copy/rename/cut/move/delete, all forty Preview integration cases, native Wayland startup, PackageKit wire inspection and four hash-verified codec fixtures. Fedora also passed its live sandbox/root probe with SELinux enforcing.

Reinstall/remove preserved stock Dolphin files and generated user-preference canaries. Debian purge removed the owned system profile while preserving user data. Every runtime/lifecycle receipt is bound to its actual installer SHA-256.

## Earlier failures and exact rechecks

Initial missing fixture-generator cases were rejected, including four skipped video checks. The QA environment now declares the independent fixture generator and prepares a real setup fixture before the original test deadlines. Concurrent VM provisioning also produced one Ubuntu help timeout and one Fedora Word-preview timeout. Complete rechecks passed on the identical installers after task provisioning I/O was deprioritized; application checks retain normal I/O priority.

Original failed attempts remain private. No application timeout, assertion, test count, sandbox rule or SELinux policy was relaxed to obtain acceptance.

## Scope and publication

This validates the recorded Linux x86_64 distribution/library states. It does not certify physical storage/audio/GPU devices, live SMB/SFTP fixtures, complete GNOME sessions, every browser/VM chooser client or unknown future distributions. The [desktop integration test guide](testing.md#desktop-defaults-and-file-dialog-integration) retains its separate client-specific scope.

Raw profiles, QA tools and logs remain local. Public release material uses reviewed summaries, exact checksums, corresponding source/build inputs and retained notices. Later documentation-only changes do not alter or recertify the installer bytes above. Earlier [2026-11-25](validation/2026-11-25-release-0.1.0.json) and [2026-11-26](validation/2026-11-26-ubuntu-deb-compatibility-fix.json) receipts retain their original artifact identities.

See [the changelog](../CHANGELOG.md), [testing](testing.md), [DEB packaging](packaging.md), [Fedora packaging](fedora-packaging.md) and [release preparation](releasing.md).
