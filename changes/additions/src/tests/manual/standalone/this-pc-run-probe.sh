#!/bin/sh
set -eu
build_dir=$1
test_dir=$2
shift 2
mkdir -p "$test_dir/config" "$test_dir/data" "$test_dir/cache" "$test_dir/state" "$test_dir/runtime" "$test_dir/fixture"
chmod 700 "$test_dir/runtime"
for name in Desktop Documents Incoming Music Pictures Videos; do
    mkdir -p "$test_dir/fixture/$name"
done
cat > "$test_dir/config/user-dirs.dirs" <<END
XDG_DESKTOP_DIR="$test_dir/fixture/Desktop"
XDG_DOCUMENTS_DIR="$test_dir/fixture/Documents"
XDG_DOWNLOAD_DIR="$test_dir/fixture/Incoming"
XDG_MUSIC_DIR="$test_dir/fixture/Music"
XDG_PICTURES_DIR="$test_dir/fixture/Pictures"
XDG_VIDEOS_DIR="$test_dir/fixture/Videos"
END
printf '%s\n' 'Winix Explorer This PC probe' > "$test_dir/fixture/sentinel.txt"
exec dbus-run-session --config-file="$(dirname "$build_dir")/build-standalone/this-pc-dbus.conf" -- env QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=1 LANG=C.UTF-8 LC_ALL=C.UTF-8 \
    XDG_CONFIG_HOME="$test_dir/config" XDG_DATA_HOME="$test_dir/data" XDG_CACHE_HOME="$test_dir/cache" \
    XDG_STATE_HOME="$test_dir/state" XDG_RUNTIME_DIR="$test_dir/runtime" \
    THIS_PC_FIXTURE="$test_dir/fixture" LD_PRELOAD="$(dirname "$build_dir")/build-standalone/this-pc-verification.so" \
    "$build_dir/bin/winixexplorer" --new-window "${1:-$test_dir/fixture}"
