#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Shared full-runtime and license helpers, with Debian policy as the default."""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess

PRIVATE_LIB = Path('usr/lib/winixexplorer')
PLUGIN_ROOT = PRIVATE_LIB / 'plugins'
ADDONS = ('thispc', 'ribbon', 'explorer-experience', 'context-menu', 'winixpreview')
FFMPEG_MINIMUM_VERSION = '7.1.1'
REQUIRED = (
    'usr/bin/winix-explorer', 'usr/bin/winixexplorer', 'usr/bin/winixpreview', 'usr/bin/winixpreview-inspect',
    'usr/libexec/winixpreview/winixpreview-worker',
    'usr/libexec/winixpreview/winixpreview-bwrap',
    'etc/apparmor.d/winix-preview-bwrap',
    'usr/share/winixpreview/apparmor/winix-preview-bwrap',
    'usr/libexec/winixexplorer-tcrypt', 'usr/libexec/winixexplorer-network-mount',
    'usr/libexec/winixexplorer-servicemenuinstaller',
    'usr/libexec/winixexplorer-filechooser',
    'usr/libexec/winixexplorer-filechooser-integration',
    'usr/bin/winixexplorer-filechooser-run',
    'usr/share/dbus-1/services/org.freedesktop.impl.portal.desktop.winix.service',
    'usr/share/xdg-desktop-portal/portals/winix.portal',
    'usr/lib/winixexplorer/libwinixexplorerprivate.so.6',
    'usr/lib/winixexplorer/libwinixexplorervcs.so.6',
    'usr/lib/winixexplorer/libwinixpreview-core.so.0',
    'usr/lib/winixexplorer/libwinixpreview-widgets.so.0',
    'usr/lib/winixexplorer/plugins/kf6/kio/thispcprotocol.so',
    'usr/lib/winixexplorer/plugins/winixexplorer/explorer-experience/kf6/kio/thumbnail.so',
    'usr/share/applications/org.winix.Explorer.desktop',
    'usr/share/applications/org.winix.Preview.desktop',
) + tuple(f'usr/lib/winixexplorer/plugins/winixexplorer/{name}.so' for name in ADDONS)

def runtime_text(name):
    return name.endswith(('.desktop', '.service', '.portal', '-network-mount', '-filechooser-integration',
                          '-filechooser-run', '/winix-preview-bwrap'))


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def elf_files(root):
    result = []
    for path in root.rglob('*'):
        if path.is_symlink() or not path.is_file():
            continue
        with path.open('rb') as source:
            header = source.read(20)
        if not header.startswith(b'\x7fELF'):
            continue
        if len(header) < 20 or header[4:6] != b'\x02\x01' or struct.unpack_from('<H', header, 18)[0] != 62:
            raise ValueError('Non-amd64 ELF payload: ' + str(path.relative_to(root)))
        result.append(path)
    return sorted(result)


def runtime_copy(stage, destination):
    """Keep the SDK in the build stage; put only runtime material in the package."""
    shutil.copytree(stage, destination, symlinks=True)
    destination.chmod(0o755)
    shutil.rmtree(destination / 'usr/include', ignore_errors=True)
    for path in list(destination.rglob('*')):
        if path.is_file() and (path.suffix == '.a' or '/cmake/' in str(path.relative_to(destination))):
            path.unlink()
    for path in sorted(destination.rglob('*'), key=lambda p: len(p.parts), reverse=True):
        if path.is_dir() and not path.is_symlink() and not any(path.iterdir()):
            path.rmdir()


def install_apparmor(root, source):
    """Own only our private helper's policy, and load/unload it with the package."""
    policy = root / 'usr/share/winixpreview/apparmor/winix-preview-bwrap'
    destination = root / 'etc/apparmor.d/winix-preview-bwrap'
    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(policy, destination)
    destination.chmod(0o644)
    control = root / 'DEBIAN'
    control.mkdir(exist_ok=True)
    (control / 'conffiles').write_text('/etc/apparmor.d/winix-preview-bwrap\n')
    for name in ('postinst', 'postrm'):
        shutil.copyfile(source / 'winixpreview/packaging/debian' / name, control / name)
        (control / name).chmod(0o755)


def payload_files(root):
    """Include configuration as well as /usr; exclude package control metadata."""
    return sorted(p for p in root.rglob('*') if p.is_file() and not p.is_symlink()
                  and p.relative_to(root).parts[0] != 'DEBIAN')


def validate_runtime(root, *, require_apparmor=True):
    """Validate every runtime component with the target's AppArmor requirement."""
    required = tuple(name for name in REQUIRED
                     if require_apparmor or name != 'etc/apparmor.d/winix-preview-bwrap')
    missing = [name for name in required if not (root / name).is_file()]
    if missing:
        raise ValueError('Incomplete full package: ' + ', '.join(missing))
    command = root / 'usr/bin/winix-explorer'
    if not command.is_symlink() or command.readlink() != Path('winixexplorer'):
        raise ValueError('Public winix-explorer command must link to the retained internal executable')
    for path in root.rglob('*'):
        relative = path.relative_to(root)
        if path.is_symlink():
            link = path.readlink()
            if link.is_absolute() or not path.resolve().is_relative_to(root.resolve()):
                raise ValueError('Unsafe runtime symlink: ' + str(relative))
        if path.is_file() and (path.suffix == '.a' or relative.parts[:2] == ('usr', 'include') or 'cmake' in relative.parts):
            raise ValueError('Development file in runtime package: ' + str(relative))
        if not path.is_symlink() and path.stat().st_mode & 0o7002:
            raise ValueError('Unsafe permissions in runtime package: ' + str(relative))
    helper = root / 'usr/libexec/winixpreview/winixpreview-bwrap'
    if helper.is_symlink() or helper.stat().st_mode & 0o7777 != 0o755:
        raise ValueError('Private sandbox helper must be a regular mode-0755 executable')
    if (root / 'usr/bin/bwrap').exists():
        raise ValueError('System Bubblewrap path in package: usr/bin/bwrap')
    for name in ('usr/bin/dolphin', 'usr/share/applications/org.kde.dolphin.desktop'):
        if (root / name).exists():
            raise ValueError('Stock Dolphin path in package: ' + name)
    binaries = elf_files(root)
    expected_elf = [root / name for name in required if not runtime_text(name)]
    resolved_elf = {path.resolve() for path in binaries}
    if any(path.resolve() not in resolved_elf for path in expected_elf):
        raise ValueError('A required runtime executable or library is not amd64 ELF')
    for path in binaries:
        rel = path.relative_to(root)
        if not (rel.is_relative_to(PRIVATE_LIB) or rel.parts[:2] in (('usr', 'bin'), ('usr', 'libexec'))):
            raise ValueError('ELF outside Winix runtime directories: ' + str(rel))
        dynamic = subprocess.check_output(['readelf', '-d', str(path)], text=True)
        symbols = subprocess.check_output(['readelf', '--dyn-syms', '--wide', str(path)], text=True)
        if re.search(r'@Qt_\S*PRIVATE_API\b', symbols):
            raise ValueError('Private Qt ABI in runtime payload: ' + str(rel))
        if rel in (Path('usr/bin/winixexplorer'), Path('usr/libexec/winixexplorer-filechooser')):
            relocations = subprocess.check_output(['readelf', '--relocs', '--wide', str(path)], text=True)
            if re.search(r'\bR_X86_64_COPY\b[^\n]*@Qt_', relocations):
                raise ValueError('Copied Qt data in Explorer executable: ' + str(rel))
        for line in dynamic.splitlines():
            if '(RPATH)' in line or '(RUNPATH)' in line:
                value = line.split('[', 1)[-1].split(']', 1)[0]
                if any(token in value for token in ('/src/', '/home/', '/tmp/', 'stage-', 'build-')):
                    raise ValueError('Build path in installed library search path: ' + str(rel))
    for name in ('usr/libexec/winixexplorer-tcrypt', 'usr/libexec/winixexplorer-network-mount'):
        if (root / name).stat().st_mode & 0o7777 != 0o755:
            raise ValueError('Incorrect system-helper mode: ' + name)
    return binaries


def license_files(directory):
    """Locate upstream notices without walking arbitrary source/test trees."""
    found = []
    for parent in [directory, *list(directory.parents)[:3]]:
        current = []
        for path in parent.iterdir():
            if path.is_file() and not path.is_symlink() and re.match(r'^(?:licen[sc]e|copying|copyright|notice)(?:[._-].*)?$', path.name, re.I):
                current.append(path)
            if path.is_dir() and not path.is_symlink() and path.name.lower() in ('license', 'licenses'):
                current.extend(p for p in path.rglob('*') if p.is_file() and not p.is_symlink())
        if current:
            found = sorted(set(current))
            break
    return found


def collect_cargo_notices(manifest, output, own_license):
    metadata = json.loads(subprocess.check_output([
        'cargo', 'metadata', '--format-version=1', '--locked', '--offline',
        '--filter-platform', 'x86_64-unknown-linux-gnu', '--manifest-path', str(manifest)], text=True))
    output.mkdir(parents=True, exist_ok=True)
    entries = []
    for package in sorted(metadata['packages'], key=lambda item: (item['name'], item['version'])):
        name, version = package['name'], package['version']
        if not re.fullmatch(r'[A-Za-z0-9_.+-]+', name + version):
            raise ValueError('Unsafe Cargo notice directory')
        folder = output / f'{name}-{version}'
        folder.mkdir()
        source = Path(package['manifest_path']).parent
        files = license_files(source) if name != 'winixpreview-office' else [own_license]
        if package.get('license_file'):
            explicit = Path(package['license_file'])
            if not explicit.is_absolute(): explicit = source / explicit
            if explicit.is_file() and explicit not in files: files.append(explicit)
        if not package.get('license') and not package.get('license_file'):
            raise ValueError('No upstream licensing declaration for Cargo crate ' + name)
        if not files:
            raise ValueError('No upstream license text found for Cargo crate ' + name)
        copied = []
        for index, path in enumerate(files):
            target = folder / f'{index + 1:02d}-{path.name}'
            shutil.copy2(path, target)
            copied.append({'file': target.name, 'sha256': digest(target)})
        entry = {'name': name, 'version': version, 'license': package.get('license'),
                 'authors': package.get('authors', []), 'repository': package.get('repository'),
                 'source': package.get('source'), 'notices': copied}
        (folder / 'metadata.json').write_text(json.dumps(entry, indent=2) + '\n')
        entries.append(entry)
    (output / 'index.json').write_text(json.dumps(entries, indent=2) + '\n')
    return len(entries)


def collect_rust_notices(prefix, output):
    output.mkdir(parents=True, exist_ok=True)
    copied = []
    for folder in ('share/doc/rust', 'share/doc/cargo'):
        base = prefix / folder
        if not base.exists(): continue
        for path in base.rglob('*'):
            if not path.is_file() or path.is_symlink(): continue
            if re.match(r'^(?:licen[sc]e|copyright|copying|notice)', path.name, re.I) or 'licenses' in path.relative_to(base).parts:
                target = output / folder.split('/')[-1] / path.relative_to(base)
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(path, target)
                copied.append(str(target.relative_to(output)))
    if not copied: raise ValueError('Rust runtime license texts were not found under the compiler prefix')
    return copied


def collect_source_notices(projects, output):
    """Keep upstream header notices for compiled host/addon source and headers."""
    blocks = []
    for label, directory in projects:
        for path in sorted(directory.rglob('*')):
            if path.is_symlink() or path.suffix not in ('.cpp', '.h', '.c') or not path.is_file(): continue
            text = path.read_text()
            header = re.match(r'\A\s*((?://[^\n]*(?:\n|$)|/\*.*?\*/\s*)+)', text, re.S)
            if header and re.search(r'copyright|SPDX-License', header.group(), re.I):
                blocks.append(label + '/' + str(path.relative_to(directory)) + '\n' + header.group().strip())
    output.write_text('\n\n'.join(blocks) + '\n')
    return len(blocks)
