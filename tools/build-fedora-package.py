#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build one x86_64 RPM for Fedora 41–45 on the Fedora 41 baseline.

Run inside Fedora. All installation uses RPM's private buildroot. This does not
install the resulting package or designate it as an official desktop release.
"""
import argparse
from datetime import date, datetime, timezone
import importlib.util
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess
import tarfile
import tempfile

from release_config import ROOT, digest, identity, product_metadata, project_urls, maintainer_parameters, rpm_description

MINIMUM_FEDORA = 41


def refresh_tree(tree, archive, previous, current):
    """Refresh checked inputs while retaining only existing build material."""
    for name, value in previous.items():
        path = tree / name
        if path.is_symlink() or not path.is_file() or digest(path) != value:
            raise ValueError('Cached source was modified outside the builder: ' + name)
    with tarfile.open(archive) as source:
        for member in source.getmembers():
            relative = Path(member.name).relative_to('WinixExplorer')
            name = str(relative)
            if not member.isfile() or relative.is_absolute() or '..' in relative.parts or name not in current:
                raise ValueError('Unexpected source archive entry')
            data = source.extractfile(member).read()
            if hashlib.sha256(data).hexdigest() != current[name]:
                raise ValueError('Source archive bytes disagree with the manifest: ' + name)
            path = tree / relative
            if path.is_symlink() or any(p.is_symlink() for p in path.parents if p != tree.parent):
                raise ValueError('Cached source path contains a symlink: ' + name)
            if not path.is_file() or digest(path) != current[name]:
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)
                path.chmod(member.mode)
    for name in previous.keys() - current.keys():
        (tree / name).unlink()
    if any(not (tree / name).is_file() or digest(tree / name) != value for name, value in current.items()):
        raise ValueError('Refreshed source is incomplete')


def requirements(root=ROOT):
    return [line.strip() for line in (root / 'tools/fedora-build-dependencies.txt').read_text().splitlines()
            if line.strip() and not line.lstrip().startswith('#')]


def render_spec(root=ROOT):
    product, release = product_metadata(root), identity(root)
    maintainer = maintainer_parameters()
    values = {'PACKAGE': product['package'], 'VERSION': release['version'], 'SUMMARY': product['summary'],
              'RPM_RELEASE': '0.1.beta' if release['type'] == 'development' else '1',
              'PACKAGER': maintainer['DEBFULLNAME'] + ' <' + maintainer['DEBEMAIL'] + '>',
              'HOMEPAGE': project_urls(root)['homepage'], 'BUGURL': project_urls(root)['bugtracker'],
              'LICENSE': product['license'], 'DEVELOPER': product['developer'],
              'CHANGELOG_DATE': date.fromisoformat(release['date']).strftime('%a %b %d %Y'),
              'DESCRIPTION': rpm_description(product),
              'BUNDLED_FFMPEG_VERSION': json.loads((root / 'tools/bundled-ffmpeg.json').read_text())['version'],
              'BUILD_REQUIRES': '\n'.join('BuildRequires:  ' + entry for entry in requirements(root))}
    text = (root / 'packaging/fedora/winix-explorer.spec.in').read_text()
    for key, value in values.items():
        if key != 'BUILD_REQUIRES':
            value = value.replace('%', '%%')
        text = text.replace('@' + key + '@', value)
    if re.search(r'@[A-Z_]+@', text):
        raise ValueError('Unresolved RPM template substitution')
    return text


def source_archive(source, artifact):
    if artifact.exists() or artifact.is_symlink():
        raise ValueError('Refusing an existing source archive')
    spec = importlib.util.spec_from_file_location('public_checker', ROOT / 'tools/check-public-source.py')
    checker = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(checker)
    report = checker.check(ROOT)
    if report['errors']:
        raise ValueError(json.dumps(report, indent=2))
    if not (source / 'CMakeLists.txt').is_file():
        raise ValueError('Provide the reconstructed host through --source-dir')
    manifest = {}
    epoch = int(os.environ.get('SOURCE_DATE_EPOCH', '0'))

    def normalize(info):
        info.uid = info.gid = 0
        info.uname = info.gname = ''
        info.mtime = epoch
        info.mode = 0o755 if info.isdir() or info.mode & 0o111 else 0o644
        info.pax_headers = {}
        return info

    with tempfile.TemporaryDirectory(prefix='fedora-source-', dir=artifact.parent) as temporary:
        complete = Path(temporary) / artifact.name
        with tarfile.open(complete, 'x:xz') as archive:
            for name in checker.inventory(ROOT):
                path = ROOT / name
                archive.add(path, arcname='WinixExplorer/' + name, filter=normalize, recursive=False)
                manifest[name] = digest(path)
            for path in sorted(source.rglob('*')):
                relative = path.relative_to(source)
                if any(part in {'.git', '.pc', '__pycache__'} for part in relative.parts):
                    continue
                if path.is_symlink():
                    raise ValueError('Unexpected host-source symlink: ' + str(relative))
                if path.is_file():
                    archive.add(path, arcname='WinixExplorer/host-source/' + str(relative), filter=normalize)
                    manifest['host-source/' + str(relative)] = digest(path)
        os.link(complete, artifact)
    return manifest


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--source-dir', type=Path, default=ROOT / 'work/source')
    p.add_argument('--target-fedora', type=int, default=MINIMUM_FEDORA,
                   help='Native build target; defaults to the Fedora 41 support baseline')
    p.add_argument('--work-dir', type=Path)
    p.add_argument('--output-dir', type=Path)
    p.add_argument('--jobs', type=int, default=3)
    p.add_argument('--resume', action='store_true', help='Retain the existing native compilation cache and rerun all RPM stages')
    p.add_argument('--refresh-source', action='store_true', help='With --resume, update checked source and retain prior inputs in history')
    p.add_argument('--spec-only', type=Path, help='Write a reviewable spec without building; works on any host')
    a = p.parse_args()
    if a.jobs < 1:
        p.error('--jobs must be positive')
    if a.target_fedora != MINIMUM_FEDORA:
        p.error('Build the shared Fedora 41–45 RPM on Fedora 41')
    if a.refresh_source and not a.resume:
        p.error('--refresh-source requires --resume')
    text = render_spec()
    if a.spec_only:
        with a.spec_only.open('x') as handle:
            handle.write(text)
        return
    os_release = dict(line.split('=', 1) for line in Path('/etc/os-release').read_text().splitlines() if '=' in line)
    if (os_release.get('ID', '').strip('"') != 'fedora'
            or os_release.get('VERSION_ID', '').strip('"') != str(a.target_fedora)):
        p.error('Build the shared RPM inside Fedora 41')
    if platform.machine() != 'x86_64':
        p.error('The initial Fedora target is x86_64')
    product, release = product_metadata(), identity()
    target = 'fedora-compatible-x86_64'
    work = (a.work_dir or ROOT / 'work' / target).resolve()
    output = (a.output_dir or ROOT / 'work/packages' / target).resolve()
    if output.exists():
        p.error('Use a new output directory; existing bundles are preserved')
    state_path = work / 'winix-build-state.json'
    toolchain = subprocess.check_output(['rpm', '-q', 'gcc', 'gcc-c++', 'glibc-devel',
                                         'qt6-qtbase-devel', 'rust', 'cargo'], text=True)
    previous = None
    if work.exists():
        if not a.resume or not state_path.is_file():
            p.error('Existing work requires --resume and a builder state; use a new directory otherwise')
        previous = json.loads(state_path.read_text())
        if previous['target_fedora'] != a.target_fedora or previous['toolchain'] != toolchain:
            p.error('The native target/toolchain changed; use a separate build cache')
    else:
        if a.resume:
            p.error('No existing work to resume')
        for name in ('SOURCES', 'SPECS', 'BUILD', 'BUILDROOT', 'RPMS', 'SRPMS'):
            (work / name).mkdir(parents=True)
    spec_file = work / 'SPECS/winix-explorer.spec'
    source = work / 'SOURCES' / f'{product["package"]}-{release["version"]}-fedora-source.tar.xz'
    resume = []
    if previous:
        history = work / 'history' / datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%S%f')
        history.mkdir(parents=True)
        fresh = history / 'refreshed-source.tar.xz'
        inputs = source_archive(a.source_dir.resolve(), fresh)
        if inputs != previous['source_files_sha256'] and not a.refresh_source:
            p.error('Source changed; review it and use --resume --refresh-source')
        trees = [path for path in [work / 'BUILD/WinixExplorer', *work.glob('BUILD/*/WinixExplorer')]
                 if (path / 'host-source/CMakeLists.txt').is_file()]
        if len(trees) != 1:
            p.error('Cannot identify a unique prepared source tree; use a new directory')
        for path in [source, spec_file, state_path]:
            shutil.copy2(path, history / ('previous-' + path.name))
        refresh_tree(trees[0], fresh, previous['source_files_sha256'], inputs)
        # Preserve earlier binary/source RPMs without treating them as products
        # of the next build when a neutral RPM release number changes.
        for directory in ('RPMS', 'SRPMS'):
            for artifact in (work / directory).rglob('*.rpm'):
                retained = history / directory / artifact.relative_to(work / directory)
                retained.parent.mkdir(parents=True, exist_ok=True)
                shutil.move(artifact, retained)
        for name in ['runtime', 'rpm-files.list', 'test-stage', 'test-results']:
            if (trees[0] / name).exists():
                shutil.move(trees[0] / name, history / name)
        shutil.copy2(fresh, source)
        resume = ['--noprep']
    else:
        inputs = source_archive(a.source_dir.resolve(), source)
    spec_file.write_text(text)
    state_path.write_text(json.dumps({'target_fedora': a.target_fedora, 'toolchain': toolchain,
                                     'source_files_sha256': inputs}, indent=2) + '\n')
    subprocess.run(['rpmbuild', '-ba', '--noclean', *resume, '--define', '_topdir ' + str(work),
                    '--define', '_smp_build_ncpus ' + str(a.jobs), str(spec_file)], check=True)
    artifacts = sorted(work.glob('RPMS/x86_64/*.rpm')) + sorted(work.glob('SRPMS/*.rpm'))
    if len(artifacts) != 2:
        raise RuntimeError('Expected one full runtime RPM and one source RPM')
    output.mkdir(parents=True)
    for path in [*artifacts, source, spec_file]:
        shutil.copy2(path, output / path.name)
    versions = subprocess.check_output(['rpm', '-qa', '--qf', '%{NAME} %{EVR}.%{ARCH}\n'], text=True)
    (output / 'environment-versions.txt').write_text('\n'.join(sorted(versions.splitlines())) + '\n')
    receipt = {'schema': 1, 'created_utc': datetime.now(timezone.utc).isoformat(),
               'distribution': f'Fedora {a.target_fedora}', 'architecture': 'x86_64', 'product': product, 'release': release,
               'support_baseline': MINIMUM_FEDORA,
               'intended_fedora_versions': [41, 42, 43, 44, 45],
               'candidate': True, 'official_release': False, 'installed_on_host': False,
               'native_compilation_cache_resumed': bool(previous),
               'source_files_sha256': inputs, 'artifacts_sha256': {path.name: digest(path) for path in artifacts}}
    (output / 'build-receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
    sums = [(path.name, digest(path)) for path in sorted(output.iterdir()) if path.is_file()]
    (output / 'SHA256SUMS').write_text(''.join(value + '  ' + name + '\n' for name, value in sums))
    print(json.dumps({'output': str(output), 'artifacts': receipt['artifacts_sha256']}, indent=2))


if __name__ == '__main__':
    main()
