#!/bin/sh
set -eu

project_root=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
# Older launch commands may still pass this option. Installed plugins determine availability.
if [ "${1:-}" = --with-winixpreview ]; then
    shift
fi

app_bin="${WINIXEXPLORER_EXECUTABLE:-$HOME/.local/libexec/winixexplorer}"
if [ ! -x "$app_bin" ]; then
    app_bin="$project_root/work/build-host/bin/winixexplorer"
fi
if [ ! -x "$app_bin" ]; then
    printf 'Missing WinixExplorer executable at %s. See README.md for build instructions.\n' "$app_bin" >&2
    exit 1
fi

desktop_config="${XDG_CONFIG_HOME:-$HOME/.config}"
desktop_data="${XDG_DATA_HOME:-$HOME/.local/share}"

# Plasma resolves native Wayland window icons using the desktop entry in the session's data directories.
app_id=org.winix.Explorer
desktop_file="$desktop_data/applications/$app_id.desktop"
desktop_icon="$desktop_data/icons/hicolor/scalable/apps/$app_id.svg"
branding="$project_root/changes/additions"
if [ ! -e "$desktop_file" ] || grep -qx 'X-WinixExplorer-Development=true' "$desktop_file"; then
    mkdir -p "$desktop_data/applications" "$desktop_data/icons/hicolor/scalable/apps"
    if ! cmp -s "$branding/assets/branding/$app_id.svg" "$desktop_icon"; then
        icon_temp=$(mktemp "$desktop_icon.XXXXXX")
        install -m 644 "$branding/assets/branding/$app_id.svg" "$icon_temp"
        mv -fT -- "$icon_temp" "$desktop_icon"
    fi

    # Exec uses desktop-entry escaping followed by argument quoting.
    desktop_exec=$(printf '%s' "$project_root/run-winixexplorer.sh" |
        sed 's/%/%%/g; s/[\\"$`]/\\&/g; s/\\/\\\\/g')
    desktop_temp=$(mktemp "$desktop_file.XXXXXX")
    # Keep the folder MIME type so Plasma can offer this launcher as a file manager.
    sed '/^Exec=/d' "$branding/packaging/debian/$app_id.desktop" >"$desktop_temp"
    printf 'Exec=/bin/sh "%s" %%u\nX-WinixExplorer-Development=true\n' "$desktop_exec" >>"$desktop_temp"
    if cmp -s "$desktop_temp" "$desktop_file"; then
        rm -- "$desktop_temp"
    else
        chmod 644 "$desktop_temp"
        mv -fT -- "$desktop_temp" "$desktop_file"
        if command -v update-desktop-database >/dev/null 2>&1; then
            update-desktop-database "$desktop_data/applications" ||
                printf 'Could not refresh the application MIME database.\n' >&2
        fi
    fi
fi

profile="$desktop_data/winixexplorer-dev"
theme_config="$profile/desktop-config"
mkdir -p "$profile/config" "$profile/data" "$profile/cache" "$profile/state" "$theme_config"

# Recent Files reads the session daemon's live database, including SQLite WAL files.
# Share only its resources directory and preserve any existing profile history.
activity_resources="$profile/data/kactivitymanagerd/resources"
if [ ! -e "$activity_resources" ] && [ ! -L "$activity_resources" ]; then
    mkdir -p "$profile/data/kactivitymanagerd"
    ln -s -- "$desktop_data/kactivitymanagerd/resources" "$activity_resources"
fi

# Timeline, tags and indexed searches read the desktop's live Baloo database.
# Keep the index and its lock together; preserve a populated profile index.
baloo_index="$profile/data/baloo"
if [ ! -L "$baloo_index" ]; then
    if [ -e "$baloo_index" ] && ! rmdir -- "$baloo_index" 2>/dev/null; then
        baloo_backup=$(mktemp -d "$profile/data/baloo-before-sharing.XXXXXX")
        mv -- "$baloo_index" "$baloo_backup/baloo"
    fi
    ln -s -- "$desktop_data/baloo" "$baloo_index"
fi

# Inherit KDE appearance through a fallback directory outside the writable profile config.
if [ -r "$desktop_config/kdeglobals" ]; then
    ln -sfn -- "$desktop_config/kdeglobals" "$theme_config/kdeglobals"
elif [ -L "$theme_config/kdeglobals" ]; then
    unlink -- "$theme_config/kdeglobals"
fi

# Give the isolated profile the desktop's folder locations without exposing the original file for writes.
user_dirs_cache="$theme_config/desktop-user-dirs.dirs"
user_dirs_profile="$profile/config/user-dirs.dirs"
if [ -r "$desktop_config/user-dirs.dirs" ]; then
    user_dirs_temp=$(mktemp "$theme_config/user-dirs.XXXXXX")
    cp -- "$desktop_config/user-dirs.dirs" "$user_dirs_temp"
    mv -fT -- "$user_dirs_temp" "$user_dirs_cache"
    if [ ! -e "$user_dirs_profile" ] && [ ! -L "$user_dirs_profile" ]; then
        ln -s -- "$user_dirs_cache" "$user_dirs_profile" || [ -r "$user_dirs_profile" ]
    fi
fi

set -- "$app_bin" "$@"
for plugin_root in \
    "$project_root/work/install-this-pc/plugins" \
    "$project_root/work/install-winixpreview-plugin/plugins" \
    "$project_root/work/install-ribbon/plugins" \
    "$project_root/work/install-explorer-experience/plugins" \
    "$project_root/work/install-context-menu/plugins"; do
    if [ -d "$plugin_root" ]; then
        QT_PLUGIN_PATH="$plugin_root${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}"
        export QT_PLUGIN_PATH
    fi
done

# WinixCopy's private capture library observes authoritative KIO file events. Keep
# its state in the desktop's persistent log directory outside this app profile.
winixcopy_runner="${WINIXCOPY_PREFIX:-$HOME/.local}/bin/winixcopy-run"
winixcopy_capture="${WINIXCOPY_PREFIX:-$HOME/.local}/lib/winixcopy/capture/libKF6KIOCore.so.6"
winixcopy_job_binding="${WINIXCOPY_PREFIX:-$HOME/.local}/lib/winixcopy/capture/libKF6JobWidgets.so.6"
if [ -x "$winixcopy_runner" ] && [ -r "$winixcopy_capture" ] && [ -r "$winixcopy_job_binding" ]; then
    set -- "$winixcopy_runner" "$@"
fi

exec env WINIXEXPLORER_DESKTOP_DATA_HOME="$desktop_data" \
    WINIXEXPLORER_DESKTOP_CONFIG_HOME="$desktop_config" \
    WINIXEXPLORER_DESKTOP_CONFIG_DIRS="${XDG_CONFIG_DIRS:-/etc/xdg}" \
    WINIXEXPLORER_DESKTOP_DATA_DIRS="${XDG_DATA_DIRS:-/usr/local/share:/usr/share}" \
    WINIXEXPLORER_DESKTOP_CACHE_HOME="${XDG_CACHE_HOME:-$HOME/.cache}" \
    WINIXEXPLORER_DESKTOP_STATE_HOME="${XDG_STATE_HOME:-$HOME/.local/state}" \
    WINIXCOPY_LOG_DIRECTORY="${WINIXCOPY_LOG_DIRECTORY:-${XDG_STATE_HOME:-$HOME/.local/state}/winixcopy/logs}" \
    XDG_CONFIG_HOME="$profile/config" \
    XDG_CONFIG_DIRS="$theme_config:${XDG_CONFIG_DIRS:-/etc/xdg}" \
    XDG_DATA_HOME="$profile/data" \
    XDG_DATA_DIRS="$project_root/work/install-context-menu/share:$project_root/work/build-host/share:$desktop_data:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}" \
    XDG_CACHE_HOME="$profile/cache" \
    XDG_STATE_HOME="$profile/state" \
    "$@"
