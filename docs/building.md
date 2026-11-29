# Building from source

The supported initial build target is Debian 13, Linux x86_64, Qt 6.8 and KDE Frameworks/Plasma 6. The host uses public Qt APIs; it does not require Qt private development headers or an exact Qt private ABI. Linux GCC/Clang builds use `-fPIC` to keep Qt objects in their owning shared libraries instead of ELF copy relocations. Ordinary minimum-version requirements remain. Build and test against each intended distribution's library environment before claiming binary compatibility.

## Dependencies

Run `sudo sh tools/install-build-deps.sh` on Debian 13, or run it as root in a disposable Debian 13 container. The [complete package list](../tools/debian-build-dependencies.txt) is shared by the documentation and CI. It installs build tools and optional backend development headers, without changing apt sources or choosing a default file manager. Ordinary runtime use also needs KDE I/O workers and the desktop services appropriate to each feature.

Preview's Office engines require Rust 1.91.1. `python3 tools/bootstrap-rust.py` installs checksum-pinned official compiler, Cargo and standard-library components under `work/toolchains/rust`; it does not alter the system compiler. Add `work/toolchains/rust/bin` to PATH. An existing compatible compiler can be used instead. PowerPoint also uses Debian's `esbuild`. CMake downloads pinned DocBoss, Calamine, QuickJS, Web-PPT and fflate sources; Cargo uses the checked-in lockfiles. Network access is required for the first source/toolchain/engine fetch.

## Host and optional components

From the repository root:

```sh
python3 tools/reconstruct-host.py --download
python3 tools/build.py --components all --jobs 4
```

Prepare Rust first when selecting Preview. The build tool configures separate `work/build-COMPONENT` trees and stages under `work/install-COMPONENT`. It changes no installed desktop binary or system helper. Components may be selected explicitly; `--components host explorer-experience this-pc ribbon context-menu` omits Preview. `--no-tests` is available for a deliberate build without test executables. A relocated build can use `--work-dir` and `--source-dir`; the audit runner has corresponding `--build-root` and `--stage` options.

Individual CMake projects remain supported. Use the component READMEs for their exact options. Build Experience before Preview when enabling the shared appearance SDK. This PC requires `WINIXEXPLORER_SOURCE_DIR` pointing at the reconstructed host. Preview builds its private Bubblewrap 0.13.1 helper using Meson, Ninja, libcap and SELinux development files; its runtime sandbox needs a working systemd user manager and delegated CPU, memory and task controllers; a successful compile alone does not verify that runtime.

## Launch and installation boundaries

```sh
WINIXEXPLORER_EXECUTABLE="$PWD/work/build-host/bin/winix-explorer" ./run-winixexplorer.sh
```

The launcher registers its development desktop entry/icon and uses an isolated profile beneath the user's application data directory. Existing system file-manager defaults are preserved. Optional plugins are loaded from the staged prefixes. Close/reopen a development window after rebuilding its loaded libraries.

This PC's optional privileged helpers are not installed by the build tool. To prepare a reviewable system-helper manifest:

```sh
python3 tools/install-system-helpers.py --plan work/helper-install.json
cat work/helper-install.json
pkexec /usr/bin/python3 tools/install-system-helpers.py --apply work/helper-install.json
```

That explicit installation replaces only the two named helpers under `/usr/libexec`, requires unchanged planned source hashes and rejects symlink targets. It does not operate on volumes or remove legacy helper names. Use `--destdir work/helper-stage` with `--apply` to test staging without privileges. The system installation assumes the normal `/usr/libexec` helper path; configure custom prefixes through the component's CMake install targets instead.

For complete redistributable packages, use the [Debian/Ubuntu workflow](packaging.md) or the [Fedora baseline build](fedora-packaging.md). Current 0.1.0 Beta release preparation and historical compatibility evidence are distinguished in the [README](../README.md#download-and-install). Do not distribute `work/`, a development profile or local dependency caches.
