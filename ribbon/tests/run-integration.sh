#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
set -euo pipefail

# Link against the same host target and libraries as the existing main-window tests.
if [[ $# -lt 2 || $# -gt 3 ]]; then
    printf 'Usage: %s HOST_BUILD RIBBON_PLUGINS [WINIXPREVIEW_PLUGINS]\n' "$0" >&2
    exit 2
fi
host_build=$(realpath "$1")
plugins="$host_build/bin:$(realpath "$2")"
if [[ -n ${WINIXEXPLORER_TEST_THISPC_PLUGINS:-} ]]; then
    plugins="$plugins:$(realpath "$WINIXEXPLORER_TEST_THISPC_PLUGINS")"
fi
test_source=$(realpath "$(dirname "$0")/ribbonintegrationtest.cpp")
profile=$(mktemp -d /tmp/dxr.XXXXXX)
trap 'rm -rf -- "$profile"' EXIT
build="$profile/build"
mkdir -p "$build"
moc="$(qmake6 -query QT_INSTALL_LIBEXECS)/moc"
"$moc" -o "$build/ribbonintegrationtest.moc" "$test_source"

# The local build uses Unix Makefiles. Preserve CMake's Qt definitions and linker paths.
python3 - "$host_build" "$build" "$test_source" <<'PY'
import pathlib
import shlex
import subprocess
import sys

host, build, source = map(pathlib.Path, sys.argv[1:])
testdir = host / 'src/tests'
host_test = testdir / 'CMakeFiles/thispcnavigationtest.dir'
flags = {}
for line in (host_test / 'flags.make').read_text().splitlines():
    if line.startswith(('CXX_DEFINES = ', 'CXX_INCLUDES = ', 'CXX_FLAGS = ')):
        key, value = line.split(' = ', 1)
        flags[key] = shlex.split(value)
link = shlex.split((host_test / 'link.txt').read_text())
compiler = link[0]
obj = build / 'ribbonintegrationtest.o'
subprocess.run(
    [compiler, *flags['CXX_FLAGS'], *flags['CXX_DEFINES'], *flags['CXX_INCLUDES'],
     '-I', str(build), '-c', str(source), '-o', str(obj)], check=True)
link = [arg for arg in link if not arg.endswith(('thispcnavigationtest.cpp.o', 'mocs_compilation.cpp.o'))]
link.insert(link.index('-o'), str(obj))
link[link.index('-o') + 1] = str(build / 'ribbonintegrationtest')
subprocess.run(link, cwd=testdir, check=True)
PY

run() {
    local variant=$1
    local config="$profile/$variant"
    local test_path="$PATH"
    mkdir -m 700 "$config"
    mkdir -m 700 "$config"/{c,d,k,s,r}
    shift
    local -a test_cases=()
    read -r -a test_cases <<< "${WINIX_RIBBON_TEST_FILTER:-}"
    if [[ $variant == ribbon* ]]; then
        mkdir -p "$config/d/applications" "$config/bin"
        test_path="$config/bin:$PATH"
        cat >"$config/bin/ark" <<'EOF'
#!/bin/sh
printf '%s\n' "$PWD" "$@" >"$XDG_STATE_HOME/ribbon-compress-arguments.txt"
EOF
        chmod +x "$config/bin/ark"
        cat >"$config/d/applications/ribbon-test-preferred.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Ribbon Test Preferred
Exec=/usr/bin/cp %f $config/s/shortcut-target-opened.txt
MimeType=text/plain;
EOF
        cat >"$config/d/applications/ribbon-test-alternative.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Ribbon Test Alternative
Exec=/usr/bin/cp %f $config/s/ribbon-opened.txt
MimeType=text/plain;
EOF
        cat >"$config/c/mimeapps.list" <<'EOF'
[Default Applications]
text/plain=ribbon-test-preferred.desktop;
[Added Associations]
text/plain=ribbon-test-preferred.desktop;ribbon-test-alternative.desktop;
EOF
    fi
    env QT_QPA_PLATFORM=offscreen LANG=en_US.UTF-8 LANGUAGE=en PATH="$test_path" \
        XDG_CONFIG_HOME="$config/c" XDG_DATA_HOME="$config/d" XDG_CACHE_HOME="$config/k" \
        XDG_STATE_HOME="$config/s" XDG_RUNTIME_DIR="$config/r" \
        "$@" "$build/ribbonintegrationtest" "${test_cases[@]}"
}
run classic env -u WINIXEXPLORER_TEST_RIBBON -u WINIXEXPLORER_TEST_WINIXPREVIEW QT_PLUGIN_PATH="$host_build/bin"
run ribbon env -u WINIXEXPLORER_TEST_WINIXPREVIEW WINIXEXPLORER_TEST_RIBBON=1 QT_PLUGIN_PATH="$plugins"
if [[ $# == 3 ]]; then
    preview_plugins=$(realpath "$3")
    run classic-preview env -u WINIXEXPLORER_TEST_RIBBON WINIXEXPLORER_TEST_WINIXPREVIEW=1 QT_PLUGIN_PATH="$host_build/bin:$preview_plugins"
    run ribbon-preview env WINIXEXPLORER_TEST_RIBBON=1 WINIXEXPLORER_TEST_WINIXPREVIEW=1 QT_PLUGIN_PATH="$plugins:$preview_plugins"
fi
