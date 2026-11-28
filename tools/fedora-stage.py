#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build the full native Fedora runtime in private staging directories."""
import argparse
import importlib.util
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from debian_package import (PRIVATE_LIB, collect_cargo_notices, collect_source_notices,
                            runtime_copy, validate_runtime)
from release_config import ROOT, product_metadata
from fedora_compatibility import inspect_compatibility
import bundled_ffmpeg


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--source-dir', required=True, type=Path)
    p.add_argument('--work-dir', required=True, type=Path)
    p.add_argument('--runtime-root', required=True, type=Path)
    p.add_argument('--jobs', type=int, default=3)
    a = p.parse_args()
    if a.jobs < 1:
        p.error('--jobs must be positive')
    release = dict(line.split('=', 1) for line in Path('/etc/os-release').read_text().splitlines() if '=' in line)
    if release.get('ID', '').strip('"') != 'fedora' or release.get('VERSION_ID', '').strip('"') != '41':
        p.error('The shared Fedora 41–45 RPM must be compiled on the Fedora 41 baseline')
    if not Path('/usr/share/locale/ar/LC_MESSAGES/kio6.mo').is_file():
        p.error('The required localization tests need kf6-kio-doc with its Arabic catalog; '
                'enable all RPM installation languages in the disposable builder before installing build dependencies')
    source, work, runtime = a.source_dir.resolve(), a.work_dir.resolve(), a.runtime_root.resolve()
    if runtime.exists():
        p.error('Refusing an existing runtime root')
    work.mkdir(parents=True, exist_ok=True)
    os.umask(0o022)
    # Share the existing component configuration and payload checks. Its legacy
    # DEBIAN_PACKAGE CMake option selects redistributable icons/private paths;
    # it does not invoke a Debian package manager or change the running system.
    spec = importlib.util.spec_from_file_location('component_builder', ROOT / 'tools/build-debian-package.py')
    builder = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(builder)
    # A stable SDK staging path keeps imported include/library paths unchanged
    # during incremental builds. Start with empty staging to exclude stale files.
    stage = work / 'component-stage'
    if stage.exists() or stage.is_symlink():
        if stage.is_symlink() or not stage.is_dir():
            p.error('Refusing an unexpected component staging path')
        history = Path(tempfile.mkdtemp(prefix='stage-history-', dir=work))
        shutil.move(stage, history / stage.name)
    stage.mkdir()
    ffmpeg = bundled_ffmpeg.build(ROOT, work, a.jobs)
    try:
        for component in builder.COMPONENTS:
            builder.configure_component(component, source, work, stage, a.jobs, True)
        cache = (work / 'build-winixpreview/CMakeCache.txt').read_text()
        if 'GHOSTSCRIPT_INCLUDE_DIR:PATH=GHOSTSCRIPT_INCLUDE_DIR-NOTFOUND' in cache:
            raise RuntimeError('Full Fedora package requires Ghostscript development headers')
        runtime_copy(stage, runtime)
        bundled_recipe = bundled_ffmpeg.install(ffmpeg, runtime)
    finally:
        shutil.rmtree(stage)
    # Fedora uses SELinux. Keep the upstream AppArmor template as documentation,
    # without installing Debian-specific hooks or modifying SELinux policy.
    doc = runtime / 'usr/share/doc' / product_metadata()['package']
    doc.mkdir(parents=True, exist_ok=True)
    shutil.copy2(ROOT / 'LICENSE', doc / 'LICENSE')
    shutil.copytree(ROOT / 'LICENSES', doc / 'licenses/project')
    shutil.copytree(ROOT / 'explorer-experience/vendor/kio-extras-thumbnail/LICENSES',
                    doc / 'licenses/kde-thumbnail')
    shutil.copytree(source / 'LICENSES', doc / 'licenses/kde-host')
    collect_source_notices([('host', source / 'src')] + [(name, ROOT / name) for name in
                           ('this-pc', 'ribbon', 'explorer-experience', 'context-menu', 'winixpreview')],
                          doc / 'source-notices.txt')
    shutil.copy2(source / 'packaging/debian/copyright', doc / 'copyright')
    shutil.copy2(ROOT / 'docs/licensing.md', doc / 'component-licenses.md')
    count = collect_cargo_notices(work / 'build-winixpreview/calamine/Cargo.toml',
                                 doc / 'licenses/cargo', ROOT / 'LICENSE')
    # Fedora's compiler and Cargo carry their upstream notices under %license,
    # unlike the downloaded Debian toolchain's share/doc/rust layout.
    licenses = subprocess.check_output(['rpm', '-qL', 'rust', 'cargo', 'rust-std-static'], text=True).splitlines()
    copied = []
    for name in sorted(set(licenses)):
        path = Path(name)
        if path.is_file():
            target = doc / 'licenses/rust-runtime' / path.relative_to('/')
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(path, target)
            copied.append(name)
    if not copied:
        raise RuntimeError('Fedora Rust runtime license texts were not found')
    binaries = validate_runtime(runtime, require_apparmor=False)
    compatibility = inspect_compatibility(binaries, int(release['VERSION_ID'].strip('"')))
    # Own application directories, leaving shared filesystem/locale directories
    # to Fedora. Explicit files also make uninstall completeness reviewable.
    entries = []
    for path in sorted(runtime.rglob('*')):
        relative = path.relative_to(runtime)
        name = '/' + str(relative)
        if path.is_dir() and not path.is_symlink():
            if set(relative.parts) & {'winixexplorer', 'winixpreview', 'winix-explorer'}:
                entries.append('%dir "' + name + '"')
        else:
            license_file = name.startswith('/usr/share/doc/winix-explorer/licenses/') or name.endswith('/LICENSE')
            entries.append(('%license ' if license_file else '') + '"' + name + '"')
    (ROOT / 'rpm-files.list').write_text('\n'.join(entries) + '\n')
    (work / 'runtime.json').write_text(json.dumps({'elf_count': len(binaries), 'cargo_notice_count': count,
                                                'bundled_ffmpeg': bundled_recipe,
                                                'compatibility': compatibility,
                                                'rust_license_files': copied}, indent=2) + '\n')


if __name__ == '__main__':
    main()
