#!/usr/bin/python3 -I
# SPDX-License-Identifier: GPL-2.0-or-later

import ctypes
import fcntl
import os
from pathlib import Path
import re
import stat
import subprocess
import sys
import tempfile

FSTAB = Path("/etc/fstab")
UNIT_DIRECTORY = Path("/etc/systemd/system")
SYSTEMCTL = "/usr/bin/systemctl"
LOCK = Path("/run/winixexplorer-network-mount.lock")
SYSTEM_ENV = {"PATH": "/usr/sbin:/usr/bin", "LANG": "C.UTF-8"}


def fields(line):
    return [re.sub(rb"\\([0-3][0-7]{2})", lambda match: bytes([int(match[1], 8)]), value)
            for value in line.split()]


def identity(source, filesystem):
    if filesystem in (b"cifs", b"smb3"):
        return (b"smb", source.replace(b"\\", b"/").rstrip(b"/"))
    if filesystem in (b"sshfs", b"fuse.sshfs") or filesystem == b"fuse" and source.startswith(b"sshfs#"):
        return (b"sshfs", source.removeprefix(b"sshfs#"))
    return None


def systemctl(*args):
    return subprocess.run([SYSTEMCTL, *args], text=True, stdout=subprocess.PIPE, check=True,
                          env=SYSTEM_ENV, stdin=subprocess.DEVNULL, timeout=30).stdout


def read_definition(path):
    flags = os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC
    with os.fdopen(os.open(path, flags), "rb") as source:
        info = os.fstat(source.fileno())
        if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.geteuid()
                or info.st_mode & (stat.S_IWGRP | stat.S_IWOTH)):
            raise ValueError("The mount definition is not a trusted regular file.")
        return source.read(), info


def require_unchanged(path, original, original_info):
    current, info = read_definition(path)
    if ((info.st_dev, info.st_ino, info.st_mode, info.st_uid, info.st_gid, info.st_ctime_ns)
            != (original_info.st_dev, original_info.st_ino, original_info.st_mode,
                original_info.st_uid, original_info.st_gid, original_info.st_ctime_ns) or current != original):
        raise ValueError("The mount definition changed during disconnection and was retained.")


def encode_field(value):
    return re.sub(rb"[\\\s]", lambda match: ("\\%03o" % match[0][0]).encode(), value)


def validate_source(source, filesystem):
    if any(value < 32 or value == 127 for value in source):
        raise ValueError("Invalid network source.")
    if filesystem in (b"cifs", b"smb3"):
        valid = re.fullmatch(rb"//(?:\[[0-9a-fA-F:]+\]|[A-Za-z0-9_.-]+)/[^/].*", source)
    else:
        valid = re.fullmatch(rb"(?:[A-Za-z0-9_.-]+@)?(?:\[[0-9a-fA-F:]+\]|[A-Za-z0-9_.-]+):/.*", source)
    if not valid:
        raise ValueError("Enter a valid network source without embedded credentials or options.")


def read_fstab(target, expected, source=None):
    original, info = read_definition(FSTAB)
    lines = original.splitlines(keepends=True)
    matches = []
    for number, line in enumerate(lines):
        if line.lstrip().startswith(b"#"):
            continue
        row = fields(line)
        if len(row) >= 3 and row[1] == target:
            matches.append((number, identity(row[0], row[2])))
    if len(matches) != 1 or matches[0][1] != expected:
        raise ValueError("The fstab entry changed or its mount point is defined more than once.")
    number = matches[0][0]
    if source is None:
        del lines[number]
    else:
        # Replace only the first field; preserve options, comments and spacing exactly.
        row = fields(lines[number])
        if row[2] == b"fuse" and row[0].startswith(b"sshfs#"):
            source = b"sshfs#" + source
        lines[number] = re.sub(rb"^(\s*)\S+", lambda match: match[1] + encode_field(source), lines[number], count=1)
    return original, info, b"".join(lines)


def mounted_at(target):
    mounts = []
    for line in Path("/proc/self/mountinfo").read_bytes().splitlines():
        left, separator, right = line.partition(b" - ")
        entry = fields(left)
        filesystem = fields(right)
        if separator and len(entry) >= 5 and len(filesystem) >= 2 and entry[4] == target:
            mounts.append((entry[0], *filesystem[:2]))
    return mounts


def unmount(target, expected):
    mounts = mounted_at(target)
    if not mounts:
        return
    if len(mounts) != 1 or identity(mounts[0][2], mounts[0][1]) != expected:
        raise ValueError("Another filesystem or automount is using this mount point.")
    # Pin the parent without following user-controlled symlinks while running as root.
    parent, leaf = target.rsplit(b"/", 1)
    flags = os.O_PATH | os.O_DIRECTORY | os.O_NOFOLLOW
    directory = os.open(b"/", flags)
    try:
        for component in parent.split(b"/")[1:] if parent else ():
            child = os.open(component, flags, dir_fd=directory)
            os.close(directory)
            directory = child
        pinned = os.fsencode(f"/proc/self/fd/{directory}/") + leaf
        if (os.readlink(os.fsencode(f"/proc/self/fd/{directory}")) != (parent or b"/")
                or mounted_at(target) != mounts):
            raise ValueError("The mount changed during disconnection.")
        libc = ctypes.CDLL(None, use_errno=True)
        umount_nofollow = 8
        if libc.umount2(ctypes.c_char_p(pinned), umount_nofollow) != 0:
            error = ctypes.get_errno()
            raise OSError(error, os.strerror(error), os.fsdecode(target))
    finally:
        os.close(directory)
    if mounted_at(target):
        raise ValueError("The mount point is still in use.")


def remove_fstab(target, expected, source=None):
    if FSTAB.is_symlink():
        raise ValueError("The system fstab is a symbolic link.")
    original, info, replacement = read_fstab(target, expected, source)
    with tempfile.NamedTemporaryFile(dir=FSTAB.parent, prefix=".winixexplorer-fstab-", delete=False) as output:
        temporary = Path(output.name)
        try:
            if os.fstat(output.fileno()).st_gid != info.st_gid:
                os.fchown(output.fileno(), info.st_uid, info.st_gid)
            os.fchmod(output.fileno(), stat.S_IMODE(info.st_mode))
            # Keep ACLs and security labels when replacing the original inode.
            for name in os.listxattr(FSTAB, follow_symlinks=False):
                os.setxattr(output.fileno(), name, os.getxattr(FSTAB, name, follow_symlinks=False))
            output.write(replacement)
            output.flush()
            os.fsync(output.fileno())
            unmount(target, expected)
            require_unchanged(FSTAB, original, info)
            os.replace(temporary, FSTAB)
        finally:
            temporary.unlink(missing_ok=True)


def remove_unit(unit, target, expected, source=None):
    if not unit.endswith(".mount") or "/" in unit or unit.startswith("-"):
        raise ValueError("Invalid systemd mount unit name.")
    fragment = UNIT_DIRECTORY / unit
    properties = dict(line.split("=", 1) for line in systemctl(
        "show", "--property=Id,Where,What,Type,FragmentPath,SourcePath,DropInPaths", "--", unit
    ).splitlines() if "=" in line)
    if (properties.get("Id") != unit or properties.get("FragmentPath") != str(fragment)
            or properties.get("Where") != os.fsdecode(target) or properties.get("SourcePath")
            or properties.get("DropInPaths")
            or identity(os.fsencode(properties.get("What", "")), os.fsencode(properties.get("Type", ""))) != expected
            or fragment.is_symlink() or not fragment.is_file() or fragment.stat().st_uid != os.geteuid()):
        raise ValueError("Only standalone local systemd mount definitions can be removed.")
    original, info = read_definition(fragment)
    if source is not None:
        if properties.get("Type") == "fuse" and properties.get("What", "").startswith("sshfs#"):
            source = b"sshfs#" + source
        lines = original.splitlines(keepends=True)
        section = None
        matches = []
        for number, line in enumerate(lines):
            stripped = line.strip()
            if stripped.startswith(b"["):
                section = stripped
            elif section == b"[Mount]" and re.match(rb"What\s*=", stripped):
                matches.append(number)
        if len(matches) != 1:
            raise ValueError("Expected one standalone What setting in the mount unit.")
        number = matches[0]
        if lines[number].rstrip().endswith(b"\\"):
            raise ValueError("Continued mount sources cannot be edited.")
        # systemd unit values expand percent specifiers and C-style backslash escapes.
        encoded = source.replace(b"\\", b"\\\\").replace(b"%", b"%%").replace(b" ", b"\\x20")
        lines[number] = b"What=" + encoded + b"\n"
        with tempfile.NamedTemporaryFile(dir=fragment.parent, prefix=".winixexplorer-mount-", delete=False) as output:
            temporary = Path(output.name)
            try:
                os.fchown(output.fileno(), info.st_uid, info.st_gid)
                os.fchmod(output.fileno(), stat.S_IMODE(info.st_mode))
                for name in os.listxattr(fragment, follow_symlinks=False):
                    os.setxattr(output.fileno(), name, os.getxattr(fragment, name, follow_symlinks=False))
                output.write(b"".join(lines))
                output.flush()
                os.fsync(output.fileno())
                unmount(target, expected)
                require_unchanged(fragment, original, info)
                os.replace(temporary, fragment)
            finally:
                temporary.unlink(missing_ok=True)
        return
    unmount(target, expected)
    require_unchanged(fragment, original, info)
    systemctl("disable", "--", unit)
    require_unchanged(fragment, original, info)
    fragment.unlink()


def main():
    updating = len(sys.argv) == 7 and sys.argv[1] == "--update-source"
    if os.geteuid() != 0 or not (len(sys.argv) == 5 or updating):
        raise ValueError("Expected an administrator-authorized network mount operation.")
    definition, path, source, filesystem = sys.argv[2:6] if updating else sys.argv[1:]
    replacement = os.fsencode(sys.argv[6]) if updating else None
    if updating:
        validate_source(replacement, os.fsencode(filesystem))
    if (not path.startswith("/") or path.startswith("//") or path == "/"
            or os.path.normpath(path) != path or any(ord(character) < 32 for character in path)):
        raise ValueError("Invalid mount point.")
    target = os.fsencode(path)
    expected = identity(os.fsencode(source), os.fsencode(filesystem))
    if expected is None:
        raise ValueError("This filesystem type is not supported.")
    flags = os.O_CREAT | os.O_NOFOLLOW | os.O_WRONLY | os.O_NONBLOCK | os.O_CLOEXEC
    with os.fdopen(os.open(LOCK, flags, 0o600), "wb") as lock:
        info = os.fstat(lock.fileno())
        if not stat.S_ISREG(info.st_mode) or info.st_uid != 0 or info.st_nlink != 1 or info.st_mode & 0o077:
            raise ValueError("Invalid network mount lock.")
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        if definition == "fstab":
            remove_fstab(target, expected, replacement)
        else:
            remove_unit(definition, target, expected, replacement)
        if Path("/run/systemd/system").exists():
            systemctl("daemon-reload")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(error, file=sys.stderr)
        sys.exit(1)
