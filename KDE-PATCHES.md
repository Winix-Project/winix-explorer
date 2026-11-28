# KDE source provenance and retained changes

Winix Explorer is based on Debian's Dolphin `4:25.04.3-1+deb13u1`. The supported host recipe applies one [consolidated patch](changes/patches/winixexplorer-host.patch.xz), then overlays readable [canonical additions](changes/additions/). [Reconstruction instructions](docs/reassemble.md) verify exact input digests. Historical topic patches must not be applied again.

The host adapts KDE KIO 6.13.0 Places code into its private source tree, retaining upstream copyright and LGPL notices. Its navigation and device actions otherwise use the distribution's KDE Frameworks libraries; the public build does not replace system KIO libraries. Shared bookmark grouping and native favorites helpers are under the canonical storage additions. Optional Experience retains attributed KDE checksum and thumbnail code with its license texts.

The host's optional FileChooser provider constructs the existing Explorer main window in selection mode and links the same main-window code. Its available Ribbon, search, navigation and Preview/Details components are reused. Canonical additions also retain the independent default-manager/Meta+E controls and reversible portal/toolkit routing helpers. These use standard KDE/freedesktop mechanisms and user-local preferences; they do not patch browser or Virtual Machine Manager source, or replace other portal services. See [desktop integration](docs/desktop-integration.md) and [file-dialog architecture](docs/file-dialogs.md).

The effective patch also retains the size-sort work-queue repair discussed in [KDE report 528607](https://bugs.kde.org/show_bug.cgi?id=528607). Upstream adoption and the status of referenced reports must be checked independently before porting to a newer source version.

Earlier SMB authentication and private-library experiments are local historical material, outside the supported public build. Their separate system-worker patches are not silently installed or required by the source recipe. Network behavior depends on the distribution's KIO workers and authentication services. Use the public [testing guide](docs/testing.md) for actual network-fixture and native-display checks.

For distribution, preserve all original notices and consult the [license map](docs/licensing.md). Building and installing the package leave stock Dolphin and the saved default file manager in place. Enabling Winix's default-manager, shortcut or picker integrations is an explicit user choice.
