# SPDX-License-Identifier: GPL-3.0-or-later
"""Disposable Debian filesystems; package commands never run on the host."""
import copy
import os
from pathlib import Path
import posixpath
import shutil
import subprocess
import tarfile

from release_config import digest, write_json


def extract_base(archive, expected, destination):
    archive, destination = Path(archive), Path(destination)
    if archive.is_symlink() or digest(archive) != expected:
        raise ValueError('Base filesystem checksum mismatch or symlink')
    if destination.exists() or destination.is_symlink():
        raise ValueError('Refusing an existing filesystem destination')
    destination.mkdir(parents=True)

    def rootfs_filter(member, target):
        member = copy.copy(member)
        if not (member.isfile() or member.isdir() or member.issym() or member.islnk()):
            raise ValueError('Base filesystem contains a device or unsupported entry')
        if member.issym() and member.linkname.startswith('/'):
            # Preserve chroot semantics without creating a host-absolute symlink.
            member.linkname = posixpath.relpath(member.linkname.lstrip('/'), posixpath.dirname(member.name))
        return tarfile.data_filter(member, target)

    with tarfile.open(archive) as source:
        source.extractall(destination, filter=rootfs_filter)
    release = (destination / 'etc/os-release').read_text()
    if 'ID=debian' not in release or 'VERSION_ID="13"' not in release:
        raise ValueError('The base filesystem must be Debian 13')
    services = destination / 'usr/sbin/policy-rc.d'
    services.parent.mkdir(parents=True, exist_ok=True)
    services.write_text('#!/bin/sh\nexit 101\n')
    services.chmod(0o755)
    write_json(destination / '.winix-release-environment.json', {'schema': 1, 'base_sha256': expected})


def prepare_fake_tools(destination):
    destination.mkdir(parents=True, exist_ok=True)
    paths = {'fakeroot': shutil.which('fakeroot'), 'faked': shutil.which('faked-sysv'),
             'libfakeroot.so': '/usr/lib/x86_64-linux-gnu/libfakeroot/libfakeroot-sysv.so'}
    for name, path in paths.items():
        if not path or not Path(path).is_file():
            raise RuntimeError('Install the Debian fakeroot package before running releases')
        shutil.copy2(Path(path).resolve(), destination / name)


def test_account(root):
    for name, line in (
        ('passwd', 'winix-test:x:1000:1000:Winix release tests:/home/test:/bin/bash\n'),
        ('group', 'winix-test:x:1000:\n'),
    ):
        path = root / 'etc' / name
        lines = path.read_text().splitlines()
        existing = [value for value in lines if value.split(':')[2:3] == ['1000']]
        if existing and not existing[0].startswith('winix-test:'):
            raise RuntimeError('The disposable base already assigns UID/GID 1000')
        if not existing:
            with path.open('a') as stream:
                stream.write(line)
    (root / 'home/test').mkdir(parents=True, exist_ok=True)


class Capsule:
    def __init__(self, root, source, work):
        self.root, self.source, self.work = map(lambda p: Path(p).resolve(), (root, source, work))
        if not self.root.is_relative_to(self.work) or not (self.root / '.winix-release-environment.json').is_file():
            raise ValueError('Package operations require a managed disposable filesystem')
        self.fake_tools = self.work / 'fake-tools'

    def command(self, command, *, root_user=False, wayland=False):
        uid = '0' if root_user else '1000'
        args = ['bwrap', '--die-with-parent', '--unshare-user', '--uid', uid, '--gid', uid,
                '--unshare-pid', '--unshare-ipc', '--unshare-uts', '--bind', str(self.root), '/',
                '--bind', str(self.work), '/work', '--ro-bind', str(self.source), '/source',
                '--ro-bind', str(self.source), '/work/source',
                '--ro-bind', str(self.fake_tools), '/release-fakeroot',
                '--proc', '/proc', '--dev', '/dev', '--tmpfs', '/tmp', '--tmpfs', '/run',
                '--ro-bind', str(Path('/etc/resolv.conf').resolve()), '/etc/resolv.conf', '--clearenv']
        environment = {'PATH': '/work/toolchain/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin',
                       'HOME': '/root' if root_user else '/home/test', 'LANG': 'en_US.UTF-8', 'LC_ALL': 'en_US.UTF-8',
                       'DEBIAN_FRONTEND': 'noninteractive', 'FAKEROOTDONTTRYCHOWN': '1',
                       'PYTHONDONTWRITEBYTECODE': '1', 'CARGO_BUILD_JOBS': '2',
                       'DBUS_SYSTEM_BUS_ADDRESS': 'unix:path=/nonexistent-system-bus'}
        if wayland:
            runtime = Path(os.environ.get('XDG_RUNTIME_DIR', '/nonexistent'))
            display = os.environ.get('WAYLAND_DISPLAY', '')
            socket = runtime / display
            if not display or not socket.is_socket():
                raise RuntimeError('Native Wayland check requires a real Wayland session')
            args += ['--perms', '0700', '--dir', str(runtime), '--ro-bind', str(socket), str(socket)]
            environment.update(XDG_RUNTIME_DIR=str(runtime), WAYLAND_DISPLAY=display, QT_QPA_PLATFORM='wayland')
        for key, value in environment.items():
            args += ['--setenv', key, value]
        args += ['--chdir', '/source']
        if root_user:
            args += ['/release-fakeroot/fakeroot', '-l', '/release-fakeroot/libfakeroot.so',
                     '-f', '/release-fakeroot/faked', '--']
        return args + list(map(str, command))

    def run(self, command, log, *, root_user=False, wayland=False, timeout=3600):
        log = Path(log)
        log.parent.mkdir(parents=True, exist_ok=True)
        with log.open('w') as output:
            subprocess.run(self.command(command, root_user=root_user, wayland=wayland),
                           stdout=output, stderr=subprocess.STDOUT, check=True, timeout=timeout)


def provision(capsule, packages, log_dir):
    log_dir.mkdir(parents=True, exist_ok=True)
    capsule.run(['apt-get', '-o', 'APT::Update::Error-Mode=any', 'update'], log_dir / 'update.log', root_user=True)
    capsule.run(['apt-get', 'install', '-y', '--no-install-recommends', *packages], log_dir / 'install.log', root_user=True)
    for language in ('en_US', 'en_GB'):
        capsule.run(['localedef', '-i', language, '-f', 'UTF-8', language + '.UTF-8'],
                    log_dir / (language + '.log'), root_user=True)
    test_account(capsule.root)
    capsule.run(['dpkg-query', '-W', '-f=${binary:Package} ${Version}\n'], log_dir / 'versions.log')
