#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
set -eu
umask 022

if [ "$#" -ne 1 ]; then
    printf 'Usage: %s /path/to/debian-build\n' "$0" >&2
    exit 2
fi

build_dir=$(cd -- "$1" && pwd)
repo_dir=$(cd -- "$(dirname -- "$0")/../.." && pwd)
if ! grep -qx 'WINIXEXPLORER_DEBIAN_PACKAGE:BOOL=ON' "$build_dir/CMakeCache.txt"; then
    printf 'Configure the build with -DWINIXEXPLORER_DEBIAN_PACKAGE=ON first.\n' >&2
    exit 2
fi

base_version=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' "$build_dir/CMakeCache.txt")
version=${WINIXEXPLORER_PACKAGE_VERSION:-"${base_version}+winix1~deb13u1"}
dpkg --validate-version "$version"
arch=$(dpkg-architecture -qDEB_HOST_ARCH)
package_name=$(python3 - "$repo_dir/packaging/debian/org.winix.Explorer.metainfo.xml" <<'PYXML'
import re, sys, xml.etree.ElementTree as ET
name = ET.parse(sys.argv[1]).findtext('pkgname', '')
if not re.fullmatch(r'[a-z0-9][a-z0-9+.-]+', name):
    raise SystemExit('Invalid canonical Debian package name')
print(name)
PYXML
)
maintainer="${DEBFULLNAME:-JokanderX} <${DEBEMAIL:-winixexplorer@localhost}>"

work_dir=$(mktemp -d "$build_dir/deb-stage.XXXXXXXX")
trap 'find "$work_dir" -xdev -depth -delete' EXIT
stage="$work_dir/debian/$package_name"
mkdir -p "$stage/DEBIAN"
DESTDIR="$stage" cmake --install "$build_dir"

app="$stage/usr/bin/winixexplorer"
service_installer="$stage/usr/libexec/winixexplorer-servicemenuinstaller"
lib_dir="$stage/usr/lib/winixexplorer"
move_action="$lib_dir/plugins/kf6/kfileitemaction/movetonewfolderitemaction.so"
search_worker="$lib_dir/plugins/kf6/kio/winixexplorersearch.so"
test -x "$app" && test -x "$service_installer" && test -f "$move_action" && test -f "$search_worker"
install -m 644 "$repo_dir/packaging/debian/copyright" "$stage/usr/share/doc/$package_name/copyright"

cat > "$work_dir/debian/control" <<EOF
Source: $package_name
Section: utils
Priority: optional
Maintainer: $maintainer

Package: $package_name
Architecture: any
Description: Winix Explorer file manager for KDE
EOF

cat > "$work_dir/debian/shlibs.local" <<EOF
libwinixexplorerprivate 6 $package_name
libwinixexplorervcs 6 $package_name
EOF

shlib_deps=$(
    cd "$work_dir"
    dpkg-shlibdeps -O -x"$package_name" -l"$lib_dir" -S"$stage" \
        -e"$app" -e"$service_installer" -e"$move_action" -e"$search_worker" -e"$lib_dir/libwinixexplorerprivate.so.6" -e"$lib_dir/libwinixexplorervcs.so.6"
)
shlib_deps=${shlib_deps#shlibs:Depends=}
test -n "$shlib_deps"
case "$shlib_deps" in
    *qt6-base-private-abi*) printf 'Unexpected private Qt ABI dependency.\n' >&2; exit 1 ;;
esac
installed_size=$(du -sk "$stage/usr" | cut -f1)

cat > "$stage/DEBIAN/control" <<EOF
Package: $package_name
Version: $version
Section: utils
Priority: optional
Architecture: $arch
Maintainer: $maintainer
Installed-Size: $installed_size
Depends: $shlib_deps, dolphin-data, baloo6
Conflicts: winixexplorer
Replaces: winixexplorer
Recommends: kio-extras, qt6-image-formats-plugins, plasma-integration, breeze-icon-theme
Description: Winix Explorer file manager for KDE
 Winix Explorer installs alongside KDE Dolphin and supports optional
 This PC and Winix Preview plugins.
EOF
(
    cd "$stage"
    find usr -type f -print0 | LC_ALL=C sort -z | xargs -0 md5sum > DEBIAN/md5sums
)

output_dir="$build_dir/packages"
mkdir -p "$output_dir"
artifact="$output_dir/${package_name}_${version}_${arch}.deb"
dpkg-deb --root-owner-group --build "$stage" "$work_dir/winixexplorer.deb"
mv -- "$work_dir/winixexplorer.deb" "$artifact"
printf '%s\n' "$artifact"
