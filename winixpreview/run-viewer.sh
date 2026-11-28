#!/bin/sh
set -eu
preview_root=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
preview_install="${WINIXPREVIEW_INSTALL_DIR:-$preview_root/work/install}"
preview_executable="$preview_install/bin/winixpreview"
if [ ! -x "$preview_executable" ]; then
    printf 'WinixPreview executable not found at %s. See README.md.\n' "$preview_executable" >&2
    exit 1
fi
exec "$preview_executable" "$@"
