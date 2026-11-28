# Testing

The [unified release workflow](release-workflow.md) runs the shared required suite list, package/runtime checks and desktop-session checks and writes a resumable report. The [policy](../tools/release-policy.json) is shared with CI. Individual commands below remain available for focused development checks.

Use disposable HOME/XDG profiles for UI tests. The maintained [audit runner](../tools/run-audit-checks.py) supplies private settings, temporary file fixtures and per-suite logs/results. It does not use personal documents as fixtures.

Headless tests use the Debian KDE platform integration and an explicit Breeze icon theme, plus a small application-menu fixture inside each private profile. The This PC tests that create their own profiles prepare the same menu locally. These are real KService/Qt paths with synthetic desktop entries; an existing Plasma session's application cache is not required. Cleanup refuses to traverse a live mount and preserves a profile if it cannot be safely removed.

## Repository and build checks

```sh
python3 -B tools/check-public-source.py
python3 -B -m unittest discover -s tests -v
```

The GitHub workflow installs the shared Debian 13 dependency list, reconstructs the pinned host, builds the host and optional modules, exercises publication/tool regressions and runs selected isolated CTest suites. It also builds the complete amd64 Debian package, installs it and checks all five loaded addons using a disposable offscreen profile before purging it. A workflow checked into source is not a claim that a hosted run has already succeeded; consult the actual run for the revision being reviewed.

## Local component checks

After building:

```sh
python3 tools/run-audit-checks.py --component host --output work/qa-checks/base
python3 tools/run-audit-checks.py --component host --host-plugins all --output work/qa-checks/all
python3 tools/run-audit-checks.py --component this-pc --component explorer-experience --output work/qa-checks/components
python3 tools/run-audit-checks.py --component winixpreview --output work/qa-checks/preview
```

All-plugin checks require the staged components. `--filter` selects test names. `--build-root` and `--stage` point at relocated build/install parents. The runner records failed and skipped results explicitly; do not relabel earlier failures after rerunning a repaired suite.

Preview's widget/integration tests require a real systemd user session, Bubblewrap and delegated resource controllers. Ordinary headless container CI runs Preview protocol/settings checks, without weakening its sandbox to run the remaining tests. Live SMB/SFTP fixtures, native Wayland/X11 checks, privileged storage operations and clean desktop package installation remain explicit release checks. A network test skipped without its fixture is not a pass for that network feature.

The earlier local source review passed the host base/all-plugin matrices and component suites, including targeted sanitizer regressions. Its workstation captures and raw logs are private. Repeat the relevant public commands on the source revision you intend to distribute; archived local evidence is not a substitute for reproducibility.

For Context Menu's full two-theme integration and real Open With fixture checks, use its [component instructions](../context-menu/README.md). Use synthetic mount/device names and disposable files for captures. Screenshots remain local until reviewed for publication.

## Startup activation and public Qt ABI

The required `startupactivationtest` launches the actual Explorer executable with a disposable profile and a synthetic existing-window D-Bus service. It checks folder forwarding, absent and competing X11/Wayland tokens, and explicit new-window startup. The regular audit runner exercises its offscreen path. To exercise each native platform on a suitable desktop session, run:

```sh
WINIX_STARTUP_TEST_PLATFORM=xcb dbus-run-session -- work/build-host/bin/startupactivationtest
WINIX_STARTUP_TEST_PLATFORM=wayland dbus-run-session -- work/build-host/bin/startupactivationtest
```

The X11 case verifies that the startup ID survives QApplication consuming `DESKTOP_STARTUP_ID`; Wayland continues forwarding its own activation token. Use a private bus without service activation for standalone native QA. Runtime payload validation rejects direct imports of Qt private symbols, and dependency generation rejects an unexpected `qt6-base-private-abi` requirement. The host and chooser also reject ELF copy relocations for Qt objects; their Linux GCC/Clang build uses `-fPIC`. Check newer Qt runtimes separately with matching Qt modules; removing the exact private ABI requirement does not itself certify every later Qt release or another distribution.

## Desktop defaults and file-dialog integration

Test the four opt-in controls in Configure → Winix → General: default file manager, Meta+E, portal file selection and additional GTK/Qt routing. Check that the additional-routing option requires the portal option. Verify Apply/OK, Cancel and staged Restore Defaults, restoration of previous handlers/shortcuts, and preservation of later external choices. Run default-manager/shortcut checks on a disposable profile and private session bus, as supplied by the audit runner; they must not change the reviewer's real desktop bindings.

The chooser's maintained runner supplies its own temporary profiles, a private bus and fixtures:

```sh
python3 changes/additions/src/filechooser/tests/run-tests.py \
  --build-dir work/build-host --output-dir work/qa-file-dialogs --unit-only
```

For native GTK/Qt/browser checks, omit `--unit-only` and supply the documented Xvfb, Qt portal plugin and browser requirements. Pass the staged Ribbon, Experience and Preview roots with `--winix-plugin-dir` to require the full-interface checks. Use `--provider` to test activation of an installed provider. Add `--virt-manager` only when the installed Debian manager helper is available; it exercises ISO selection, folder selection and cancellation through the actual helper without opening a VM connection. See [the runner details](file-dialogs.md#build-and-verification).

Verify that a browser upload or Save As request reaches Winix; an automatic download without a location prompt is not a chooser test. Also check the shared Ribbon/search/preview interface, local/mounted paths, multiple files, filters, Unicode, overwrite confirmation, cancellation and repeated provider activation. Real preview rendering requires a systemd user session; a private-bus layout check alone does not prove that rendering worked.

The [shared-window record](validation/2026-11-24-file-dialog-main-window.json) and [Virtual Machine Manager record](validation/2026-11-25-virt-manager-file-dialogs.json) identify the dated native, live Wayland, installed-service, launcher and rollback checks. The initial chooser record describes the earlier standalone shell. Later General-tab grouping and contextual-help checks are recorded in the development log; these are local observations, not a current package-release certificate. Custom/forced internal pickers, Qt 5, unmounted remote selections and app-specific sandbox grants retain their recorded limits.

## Current Beta packages

The [2026-11-28 final receipt](release-validation-20261128.md) identifies the
accepted 0.1.0 Beta DEB and RPM. The same DEB passed Debian 13 and Ubuntu
25.04/25.10/26.04/26.10; the same RPM passed Fedora 41/42/43/44/45. Every state
passed all forty Preview integration cases with zero skips, installed metadata,
payload/startup, real GUI operations, native Wayland, codec and lifecycle checks.
The official DEB desktop workflow passed all nineteen required gates and reports
ready for release. Public upload and hosted CI are separate actions.

## Dated preparation result

The [2026-11-28 repository review](validation/2026-11-28-github-source-review.json)
records local source/documentation checks for 0.1.0 Beta preparation. It does not
certify a binary release, source export, hosted CI run or public upload.

The [2026-11-23 source-publication summary](validation/2026-11-23-source-preparation.json) records the local seven-component build, 17 selected CTest suites, 11 publication/tool regressions, eight Open With scenarios and package/source checks. It is a dated working-tree result, not a hosted CI badge or a stable-release certificate.

The [historical local 0.1.0 validation](validation/2026-11-25-release-0.1.0.json) records the checks performed against the Debian 13 amd64 package and their limits.

## Private sandbox dependency

Preview includes the required `bubblewrap-version` suite and two integration
regressions for ignoring PATH-provided Bubblewrap and rejecting an incomplete
private runtime. Test the packaged helper and AppArmor lifecycle as described
in [the dependency guide](bundled-bubblewrap.md). Upstream test suites and actual
Ubuntu policy checks supplement the application regressions; they do not certify
full application compatibility on another distribution.

## GUI readiness and cold VM storage

The [Fedora GUI timeout diagnosis](validation/2026-11-27-fedora-gui-timeout-diagnosis.json) records controlled reproduction of the initial startup/copy failures, unchanged RPM bytes and five corrected cold runs per affected release. `tools/check-gui-file-operations.py` checks the exact file URI in the clipboard after selecting/copying, focuses the item view, verifies the destination title and waits for the selected file before F2, Cut and Delete. A mapped top-level window or a fixed pause cannot establish that an asynchronous directory listing is ready. URI checks reject empty/stale clipboard data and retain byte comparisons, cut flags, original-file preservation and the 20-second readiness bounds. Six Python regressions exercise delayed selection, empty/wrong/multiple clipboard files, application exit and late navigation.

For cold timing comparisons, inspect the **whole** qcow2 backing chain. Moving only its writable overlay to SSD still leaves old blocks and icon metadata on the original disk. With the disposable guest stopped, prepare a standalone local SSD image and compare its virtual contents before booting it:

```sh
qemu-img convert -f qcow2 -O qcow2 -c original-test.qcow2 /ssd/standalone-test.qcow2
qemu-img compare -f qcow2 -F qcow2 original-test.qcow2 /ssd/standalone-test.qcow2
qemu-img info --backing-chain /ssd/standalone-test.qcow2
```

The final command must show a standalone image. Preserve the original until content comparison succeeds. The controlled Fedora 43 case keeps 1536 MiB RAM, two vCPUs and the 20-second deadline; its five cold starts take 1.238–3.998 seconds. Fedora 45 retains its original backing disk to isolate the controller correction; a controlled delayed file fails with the old controller and passes with the exact-URI checks. Failure reports now include clipboard/window state, process wait channel, I/O and memory pressure, plus console logging. These timing fixtures describe the test environment; the supported application dependency list is unchanged.
