#!/bin/sh
# Launch the current Winix Explorer host with its installed optional preview plugin.
set -eu
project_root=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
exec /bin/sh "$project_root/run-winixexplorer.sh" "$@"
