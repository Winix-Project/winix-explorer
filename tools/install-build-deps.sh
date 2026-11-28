#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
set -eu
script_dir=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
if [ "$(id -u)" -ne 0 ]; then
    printf 'Run with administrator authentication, or inside a disposable Debian 13 container.\n' >&2
    exit 1
fi
. /etc/os-release
if [ "$ID" != debian ] || [ "$VERSION_ID" != 13 ]; then
    printf 'This dependency list targets Debian 13.\n' >&2
    exit 1
fi
apt-get -o APT::Update::Error-Mode=any update
sed '/^[[:space:]]*#/d; /^[[:space:]]*$/d' "$script_dir/debian-build-dependencies.txt" |
    xargs apt-get install -y --no-install-recommends
localedef -i en_US -f UTF-8 en_US.UTF-8
localedef -i en_GB -f UTF-8 en_GB.UTF-8
