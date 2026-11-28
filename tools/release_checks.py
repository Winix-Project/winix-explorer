# SPDX-License-Identifier: GPL-3.0-or-later
"""Shared release checks, usable inside disposable Debian environments and CI."""
import hashlib
import io
import json
import os
from pathlib import Path
import re
import signal
import subprocess
import sys
import tarfile
import tempfile
import time
import xml.etree.ElementTree as ET

from debian_package import ADDONS, payload_files, validate_runtime
from release_config import ROOT, debian_description, debian_version, digest, identity, policy, product_metadata, write_json


def inspect_package(package, extracted, control, expected):
    package, extracted, control = map(Path, (package, extracted, control))
    receipt = json.loads(package.with_name(package.name + '.json').read_text())
    if digest(package) != receipt['sha256']:
        raise ValueError('Package and build receipt checksums disagree')
    values = subprocess.check_output(['dpkg-deb', '-f', str(package), 'Version', 'Architecture'], text=True)
    if values.strip().splitlines() != ['Version: ' + debian_version(expected), 'Architecture: amd64']:
        raise ValueError('Package version or architecture disagrees with release identity')
    if extracted.exists() or control.exists():
        raise ValueError('Archive inspection requires new extraction/control directories')
    data = subprocess.check_output(['dpkg-deb', '--fsys-tarfile', str(package)])
    with tarfile.open(fileobj=io.BytesIO(data)) as archive:
        for entry in archive.getmembers():
            if (entry.uid != 0 or entry.gid != 0 or entry.isdev() or entry.isfifo()
                    or entry.name.startswith('/') or '..' in Path(entry.name).parts
                    or (not entry.issym() and entry.mode & 0o7002)
                    or (entry.issym() and entry.linkname.startswith('/'))):
                raise ValueError('Unsafe package archive member: ' + entry.name)
        archive.extractall(extracted, filter='data')
    binaries = validate_runtime(extracted)
    files = {str(p.relative_to(extracted)): digest(p) for p in payload_files(extracted)}
    if files != receipt['runtime_files_sha256']:
        raise ValueError('Extracted package differs from its complete build manifest')
    release = ET.parse(extracted / 'usr/share/metainfo/org.winix.Explorer.metainfo.xml').find('./releases/release')
    if release is None or any(release.get(key) != expected[key] for key in ('version', 'date')):
        raise ValueError('Packaged AppStream version/date disagree with release identity')
    product = product_metadata()
    package_name = subprocess.check_output(['dpkg-deb', '-f', str(package), 'Package'], text=True).strip()
    if package_name != product['package']:
        raise ValueError('Debian package name disagrees with AppStream')
    for field in ('Conflicts', 'Replaces'):
        if subprocess.check_output(['dpkg-deb', '-f', str(package), field], text=True).strip() != 'winixexplorer':
            raise ValueError('Missing legacy package rename relationship: ' + field)
    if receipt.get('product') != product:
        raise ValueError('Build receipt product identity disagrees with source')
    if product_metadata(metainfo=extracted / 'usr/share/metainfo/org.winix.Explorer.metainfo.xml') != product:
        raise ValueError('Packaged author, license or description disagrees with source')
    description = subprocess.check_output(['dpkg-deb', '-f', str(package), 'Description'], text=True)
    if description.strip() != debian_description(product).strip():
        raise ValueError('Debian description disagrees with AppStream product description')
    subprocess.run(['dpkg-deb', '--control', str(package), str(control)], check=True)
    for line in (control / 'md5sums').read_text().splitlines():
        value, name = line.split('  ', 1)
        if name not in files or hashlib.md5((extracted / name).read_bytes()).hexdigest() != value:
            raise ValueError('Package MD5 control manifest mismatch')
    dependencies = subprocess.check_output(['dpkg-deb', '-f', str(package), 'Depends'], text=True)
    if any(x.strip().split(' ', 1)[0] == 'bubblewrap' for x in dependencies.split(',')):
        raise ValueError('The private sandbox must not require the system bubblewrap package')
    profile = extracted / 'etc/apparmor.d/winix-preview-bwrap'
    if profile.read_bytes() != (extracted / 'usr/share/winixpreview/apparmor/winix-preview-bwrap').read_bytes():
        raise ValueError('Packaged AppArmor policy differs from its installed template')
    if (control / 'conffiles').read_text() != '/etc/apparmor.d/winix-preview-bwrap\n':
        raise ValueError('Private AppArmor policy must be a managed conffile')
    for required in ('qt6-svg-plugins', 'qt6-xdgdesktopportal-platformtheme', 'xdg-desktop-portal', 'kio-extras'):
        if required not in [x.strip().split(' ', 1)[0] for x in dependencies.split(',')]:
            raise ValueError('Missing runtime plugin dependency: ' + required)
    return {'sha256': digest(package), 'bytes': package.stat().st_size, 'files': len(files),
            'elf_files': len(binaries), 'cargo_notices': receipt['cargo_notice_count'],
            'ownership_modes_symlinks_md5_and_sha256_verified': True, 'product': product,
            'author_license_and_description_verified': True}


def stage_plugins(extracted, stage):
    for component in ('this-pc', 'ribbon', 'context-menu', 'explorer-experience', 'winixpreview-plugin'):
        target = stage / ('install-' + component) / 'plugins'
        target.parent.mkdir(parents=True, exist_ok=True)
        if not target.exists():
            target.symlink_to(extracted / 'usr/lib/winixexplorer/plugins', target_is_directory=True)
    library = stage / 'install-winixpreview/lib'
    library.parent.mkdir(parents=True, exist_ok=True)
    if not library.exists():
        library.symlink_to(extracted / 'usr/lib/winixexplorer', target_is_directory=True)


def case_skips(text, component, test, settings):
    if re.search(r'OK \(skipped=[1-9][0-9]*\)|Ran 0 tests?', text):
        raise ValueError('Required Python test cases were skipped or absent: ' + test)
    count = sum(int(n) for n in re.findall(r'Totals: \d+ passed, \d+ failed, (\d+) skipped', text))
    details = [{'case': name, 'reason': reason.strip()}
               for name, reason in re.findall(r'^SKIP[ \t]*:[ \t]*(\S+)[ \t]+([^\n]*)$', text, re.MULTILINE)]
    allowed = settings.get('allowed_case_skips', {}).get(component + '/' + test, [])
    if len(details) != count or any(item['case'] not in allowed for item in details):
        raise ValueError('Unapproved case skip in ' + component + '/' + test)
    return details


def matrix(source, build, extracted, stage, output):
    settings = policy(source)
    configured = settings['tests']
    stage_plugins(extracted, stage)
    rows, skips = [], []
    for component, names in configured.items():
        listing = json.loads(subprocess.check_output(['ctest', '--test-dir', str(build / ('build-' + component)),
                                                     '--show-only=json-v1'], text=True))
        available = {item['name'] for item in listing['tests']}
        missing = set(names) - available
        if missing:
            raise ValueError('Required tests are not configured: ' + ', '.join(sorted(missing)))
        directory = output / component
        command = [sys.executable, '-B', str(source / 'tools/run-audit-checks.py'), '--component', component,
                   '--build-root', str(build), '--stage', str(stage), '--output', str(directory),
                   '--filter', '^(' + '|'.join(re.escape(name) for name in names) + ')$']
        if component == 'host':
            command += ['--host-plugins', 'all']
        subprocess.run(command, check=True)
        result = json.loads((directory / 'results.json').read_text())
        if len(result) != len(names) or any(item['exit'] for item in result):
            raise ValueError('Required CTest matrix did not complete successfully')
        for item in result:
            text = Path(item['log']).read_text()
            details = case_skips(text, component, item['test'], settings)
            if details:
                skips.append({'component': component, 'test': item['test'], 'cases': len(details), 'details': details})
            rows.append({'component': component, 'test': item['test'], 'exit': item['exit']})
    report = {'passed': len(rows), 'failed': 0, 'tests': rows, 'case_skips': skips}
    write_json(output / 'results.json', report)
    return report


def qt_results(path):
    match = re.search(r'Totals: (\d+) passed, (\d+) failed, (\d+) skipped', Path(path).read_text())
    if not match or int(match[1]) == 0 or int(match[2]) or int(match[3]):
        raise ValueError('Required Qt check failed, skipped or produced no results: ' + str(path))
    return {'passed': int(match[1]), 'failed': 0, 'skipped': 0}


def legacy_package_fixture(output):
    """Make an old-name fixture to exercise APT replacement and shared file ownership."""
    output = Path(output)
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='legacy-', dir=output.parent) as temporary:
        root = Path(temporary)
        root.chmod(0o755)
        for name, contents in {
            'DEBIAN/control': 'Package: winixexplorer\nVersion: 0.1.0\nArchitecture: all\nMaintainer: Release Test <test@localhost>\nDescription: Synthetic legacy-name transition fixture\n',
            'usr/bin/winixexplorer': '#!/bin/sh\nexit 0\n',
            'usr/share/applications/org.winix.Explorer.desktop': '[Desktop Entry]\nType=Application\nName=Legacy fixture\nExec=winixexplorer\n',
            'usr/share/doc/winixexplorer/legacy-rename-fixture': 'remove this legacy-only package file\n',
        }.items():
            path = root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(contents)
            path.chmod(0o755 if name.startswith('usr/bin/') else 0o644)
        subprocess.run(['dpkg-deb', '--root-owner-group', '--build', str(root), str(output)],
                       check=True, stdout=subprocess.DEVNULL)
    return output


def runtime_baseline(root):
    profile = root / 'home/test/.config'
    profile.mkdir(parents=True, exist_ok=True)
    (profile / 'winixexplorerrc').write_text('[General]\nShowSelectionToggle=true\n\n[ReleaseTest]\nSentinel=preserve-me\n')
    (profile / 'mimeapps.list').write_text('[Default Applications]\ninode/directory=org.kde.dolphin.desktop;\n')
    names = subprocess.check_output(['dpkg-query', '--admindir=' + str(root / 'var/lib/dpkg'),
                                     '-L', 'dolphin-data'], text=True).splitlines()
    return {'preferences': {str(p.relative_to(root)): digest(p) for p in profile.iterdir() if p.is_file()},
            'dolphin': {name: digest(root / name.lstrip('/')) for name in names
                        if (root / name.lstrip('/')).is_file() and not (root / name.lstrip('/')).is_symlink()}}


def preserved(root, baseline, *, removed=False, file_names=(), retained_conffiles=()):
    for group in ('preferences', 'dolphin'):
        for name, expected in baseline[group].items():
            if digest(root / name.lstrip('/')) != expected:
                raise ValueError('Installation changed a preserved fixture: ' + name)
    remaining = [name for name in file_names if (root / name.lstrip('/')).is_file()
                 or (root / name.lstrip('/')).is_symlink()]
    allowed_conffiles = {name.lstrip('/') for name in retained_conffiles}
    unexpected = [name for name in remaining if name.lstrip('/') not in allowed_conffiles]
    if removed and unexpected:
        raise ValueError('Package removal left files: ' + ', '.join(unexpected))
    return {'synthetic_preferences_preserved': len(baseline['preferences']),
            'stock_dolphin_files_preserved': len(baseline['dolphin']),
            **({'remaining_package_files': 0,
                'retained_conffiles': [name for name in remaining if name.lstrip('/') in allowed_conffiles]} if removed else {})}


def wayland_startup(output):
    expected = {f'/usr/lib/winixexplorer/plugins/winixexplorer/{name}.so' for name in ADDONS}
    with tempfile.TemporaryDirectory(prefix='winix-native-') as temporary:
        profile = Path(temporary)
        environment = dict(os.environ, HOME=temporary, QT_QPA_PLATFORM='wayland', QT_QUICK_BACKEND='software')
        for name in ('config', 'data', 'cache', 'state'):
            (profile / name).mkdir()
            environment['XDG_' + name.upper() + '_HOME'] = str(profile / name)
        (profile / 'config/kdeglobals').write_text('[Icons]\nTheme=breeze\n')
        version = subprocess.check_output(['/usr/bin/winix-explorer', '--version'], text=True, env=environment).strip()
        if version != 'winixexplorer ' + identity()['version']:
            raise ValueError('Installed application version differs from release identity')
        output.parent.mkdir(parents=True, exist_ok=True)
        with output.with_suffix('.log').open('w') as stream:
            process = subprocess.Popen(['/usr/bin/winix-explorer', '--new-window', 'thispc:/'], env=environment,
                                       stdout=stream, stderr=subprocess.STDOUT, start_new_session=True)
            try:
                loaded, wayland = set(), False
                deadline = time.monotonic() + 25
                while time.monotonic() < deadline:
                    if process.poll() is not None:
                        raise RuntimeError('Installed application exited during native startup')
                    for proc in Path('/proc').glob('[0-9]*'):
                        try:
                            if (proc / 'exe').readlink() != Path('/usr/bin/winixexplorer'):
                                continue
                            maps = (proc / 'maps').read_text()
                            loaded.update(name for name in expected if name in maps)
                            wayland |= 'libQt6WaylandClient' in maps
                        except OSError:
                            pass
                    if loaded == expected and wayland:
                        break
                    time.sleep(0.2)
                if loaded != expected or not wayland:
                    raise RuntimeError('Native startup did not load Wayland and all five addons')
                time.sleep(2)
                if process.poll() is not None:
                    raise RuntimeError('Installed application exited after plugin loading')
            finally:
                if process.poll() is None:
                    os.killpg(process.pid, signal.SIGTERM)
                    try:
                        process.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        os.killpg(process.pid, signal.SIGKILL)
                        process.wait()
        report = {'version': version, 'display': 'Wayland', 'loaded_addons': sorted(loaded),
                  'interactive_file_operations_tested': False}
        write_json(output, report)
        return report
