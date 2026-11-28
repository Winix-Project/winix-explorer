# Legacy built-in panel smoke harness

This source-level harness is retained as implementation history for the former built-in preview panel adapter based on KDE Dolphin. It is not configured by the current CMake project.

The supported Winix Explorer integration is the independent [Winix Preview plugin](../winixexplorer/README.md). Build and install the libraries, worker and plugin with the [current host instructions](../winixexplorer/README.md). Do not apply the former in-tree source-patch build recipe to the current host.

The retained harness uses the renamed Winix Preview API and documents earlier panel, media and network checks. Current standalone, widget, protocol, decoder and settings checks live in `../../tests/`; the current host/plugin render and settings checks are described in the host development log.
