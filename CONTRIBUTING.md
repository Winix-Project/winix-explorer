# Contributing

Winix Explorer 0.1.0 Beta is experimental. Debian 13 is the reference build environment; distribution packages target Debian 13 / Ubuntu 25.04 onward and Fedora 41 onward, with the verified range and limits recorded in the [README](README.md#download-and-install). Start with the [build guide](docs/building.md) and [test guide](docs/testing.md). Keep optional components independently buildable and preserve stock KDE Dolphin settings and libraries.

Discuss substantial interface or architecture changes in an issue before writing a large patch. For a bug, include the component, distribution, Qt/KDE versions, reproduction steps and expected/observed behavior. Use synthetic file names and documents; remove personal paths, account names, hostnames and credentials from reports.

For a contribution:

1. Make one focused change, preserving existing copyright and SPDX notices.
2. Update canonical host additions under `changes/additions/`; use [source reconstruction](docs/reassemble.md) for generated host code. Regenerate the consolidated patch when changing reconstructed host files outside those additions.
3. Run the relevant checks in a disposable profile. Add a regression only when it verifies a meaningful behavior or failure boundary.
4. Update the affected documentation and the English [development log](docs/development-log.md), using date and 24-hour time in `Africa/Tunis`. Report skips and untested behavior accurately.
5. Describe the problem, resulting behavior and checks in the pull request. Keep screenshots out until their contents and metadata have been reviewed.

Context Menu changes must preserve the current menu IDs, action order and ordinary/disabled palette text. Update the Markdown command review, preserving its tables. The local historical Word review is not part of the public workflow.

Do not include generated builds, private QA captures, personal documents, configuration profiles, operation logs or secrets. Run `python3 tools/check-public-source.py` before preparing a contribution. Respect the [license and attribution map](docs/licensing.md).
