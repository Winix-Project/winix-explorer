#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
set -eu
catalog_dir=${podir:-po}
mkdir -p "$catalog_dir"
catalog_dir=$(realpath "$catalog_dir")
cd "$(dirname "$0")"
message_source=$(mktemp /tmp/dx-menu-messages.XXXXXX.cpp)
trap 'rm -f "$message_source"' EXIT HUP INT TERM
python3 - "$message_source" <<'PY'
import json
from pathlib import Path
import sys

rules = json.loads(Path("src/windows-commands.json").read_text())
labels = set(rules["commands"].values())
labels.update(label for surface in rules["labels"].values() for label in surface.values())
Path(sys.argv[1]).write_text("\n".join(
    "i18nc(\"Menu command\", " + json.dumps(label, ensure_ascii=False) + ");"
    for label in sorted(labels)
))
PY
"${XGETTEXT:-xgettext}" --from-code=UTF-8 --language=C++ \
    --keyword=i18nc:1c,2 --keyword=i18nd:2 --keyword=i18ndc:2c,3 \
    --keyword=ki18nd:2 --keyword=ki18ndc:2c,3 \
    src/*.cpp ../ribbon/src/ribbonwindow.cpp "$message_source" \
    --output="$catalog_dir/winixexplorer-context-menu.pot"
