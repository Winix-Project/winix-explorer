#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build one Debian 13 amd64 package with the host and all Explorer addons.

All CMake installs use DESTDIR. This never installs on the build machine,
changes desktop defaults, or packages local configuration/captured evidence.
"""
import argparse
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile

from debian_package import (PRIVATE_LIB, FFMPEG_MINIMUM_VERSION, collect_cargo_notices, collect_rust_notices, collect_source_notices,
                            digest, elf_files, install_apparmor, payload_files, runtime_copy, validate_runtime)
from release_config import debian_description, debian_version, identity, maintainer_parameters, product_metadata, project_urls
import bundled_ffmpeg

ROOT = Path(__file__).resolve().parent.parent
COMPONENTS = ('host', 'explorer-experience', 'this-pc', 'ribbon', 'context-menu', 'winixpreview', 'winixpreview-plugin')
FFMPEG_MINIMUM = '7:' + FFMPEG_MINIMUM_VERSION
FFMPEG_ABIS = (('libavcodec', 61), ('libavformat', 61), ('libavutil', 59),
               ('libswscale', 8), ('libswresample', 5))


def run(command, **kwargs):
    print(shlex.join(map(str, command)), flush=True)
    return subprocess.run(list(map(str, command)), check=True, **kwargs)


def configure_component(component, source, work, stage, jobs, testing):
    directory = source if component == 'host' else ROOT / ('winixpreview/integrations/winixexplorer' if component == 'winixpreview-plugin' else component)
    build = work / ('build-' + component)
    options = ['-DCMAKE_BUILD_TYPE=Release', '-DBUILD_TESTING=' + ('ON' if testing else 'OFF'),
               '-DCMAKE_INSTALL_PREFIX=/usr', '-DCMAKE_INSTALL_LIBDIR=lib/winixexplorer',
               '-DKDE_INSTALL_LIBEXECDIR=libexec', '-DKDE_INSTALL_QTPLUGINDIR=lib/winixexplorer/plugins',
               '-DCMAKE_INSTALL_RPATH=/usr/lib/winixexplorer']
    if component == 'host': options.append('-DWINIXEXPLORER_DEBIAN_PACKAGE=ON')
    if component == 'this-pc': options.append('-DWINIXEXPLORER_SOURCE_DIR=' + str(source))
    if component == 'winixpreview':
        options.append('-DWINIXPREVIEW_PRIVATE_FFMPEG_DIR=/usr/lib/winixexplorer/compat/ffmpeg')
        options.append('-DExperienceColors_DIR=' + str(stage / PRIVATE_LIB / 'cmake/ExperienceColors'))
        options.extend('-DWINIXPREVIEW_WITH_' + backend + '=ON' for backend in
                       ('MAGICK', 'GHOSTSCRIPT', 'DOCBOSS', 'CALAMINE', 'POWERPOINT', 'KIO'))
    if component == 'winixpreview-plugin':
        options.append('-DWinixPreview_DIR=' + str(stage / PRIVATE_LIB / 'cmake/WinixPreview'))
    run(['cmake', '-S', directory, '-B', build, *options])
    run(['cmake', '--build', build, '--parallel', str(jobs)])
    run(['cmake', '--install', build], env={**os.environ, 'DESTDIR': str(stage)})


def binary_dependencies(package_root, scratch):
    name = product_metadata()['package']
    maintainer = maintainer_parameters()
    (scratch / 'debian').mkdir()
    (scratch / 'debian/control').write_text(f'Source: {name}\nSection: utils\nPriority: optional\nMaintainer: '
        + maintainer['DEBFULLNAME'] + ' <' + maintainer['DEBEMAIL'] + f'>\n\nPackage: {name}\nArchitecture: amd64\nDescription: Winix Explorer file manager\n')
    local_shlibs = ''.join(f'{lib} {abi} {name}\n' for lib, abi in
        (('libwinixexplorerprivate', 6), ('libwinixexplorervcs', 6), ('libwinixpreview-core', 0), ('libwinixpreview-widgets', 0)))
    # Use the tested runtime floor rather than the build host's FFmpeg patch level.
    # These entries apply only to the verified SONAMEs; see the compatibility review.
    bundled = package_root / PRIVATE_LIB / 'compat/ffmpeg'
    local_shlibs += ''.join(f'{lib} {abi} {name if (bundled / (lib + ".so." + str(abi))).is_file() else lib + str(abi) + " (>= " + FFMPEG_MINIMUM + ")"}\n'
                           for lib, abi in FFMPEG_ABIS)
    (scratch / 'debian/shlibs.local').write_text(local_shlibs)
    command = ['dpkg-shlibdeps', '-O', '-x' + name, '-l' + str(package_root / PRIVATE_LIB), '-S' + str(package_root)]
    if bundled.is_dir(): command.append('-l' + str(bundled))
    command.extend('-e' + str(path) for path in elf_files(package_root))
    result = subprocess.check_output(command, cwd=scratch, text=True).strip()
    if not result.startswith('shlibs:Depends='): raise RuntimeError('Shared-library dependency calculation returned no dependencies')
    dependencies = result.removeprefix('shlibs:Depends=').split(', ')
    if any(value.startswith('qt6-base-private-abi') for value in dependencies):
        raise RuntimeError('The runtime payload unexpectedly requires a private Qt ABI')
    dependencies += ['dolphin-data', 'baloo6', 'kio-extras', 'systemd (>= 257)',
                     'dbus-user-session', 'python3', 'pkexec', 'packagekit', 'kio-fuse', 'qt6-qpa-plugins', 'qt6-wayland',
                     'qt6-image-formats-plugins', 'qt6-svg-plugins', 'libgs10', 'xdg-desktop-portal', 'qt6-xdgdesktopportal-platformtheme']
    return ', '.join(dict.fromkeys(dependencies))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--work-dir', type=Path, default=ROOT / 'work/debian13-amd64')
    parser.add_argument('--source-dir', type=Path, default=ROOT / 'work/source')
    parser.add_argument('--output-dir', type=Path, default=ROOT / 'work/packages/debian13-amd64')
    parser.add_argument('--version', help='Assert the version declared in AppStream; does not override application identity')
    parser.add_argument('--jobs', type=int, default=min(4, os.cpu_count() or 1))
    parser.add_argument('--testing', action='store_true', help='Also build the component test executables')
    args = parser.parse_args()
    release_identity = identity(ROOT)
    product = product_metadata(ROOT)
    maintainer = maintainer_parameters()
    if args.version is not None and args.version != release_identity['version']:
        parser.error('--version must match AppStream; update its first release entry for a new version')
    args.version = debian_version(release_identity)
    release = dict(line.split('=', 1) for line in Path('/etc/os-release').read_text().splitlines() if '=' in line)
    if release.get('ID', '').strip('"') != 'debian' or release.get('VERSION_ID', '').strip('"') != '13':
        parser.error('Build this package on Debian 13')
    if subprocess.check_output(['dpkg', '--print-architecture'], text=True).strip() != 'amd64':
        parser.error('This first binary package targets amd64')
    if args.jobs < 1: parser.error('--jobs must be positive')
    os.umask(0o022)
    run(['dpkg', '--validate-version', args.version])
    source, work, output = args.source_dir.resolve(), args.work_dir.resolve(), args.output_dir.resolve()
    if not (source / 'CMakeLists.txt').is_file(): parser.error('Reconstruct the host first with tools/reconstruct-host.py --download')
    artifact = output / f'{product["package"]}_{args.version}_amd64.deb'
    if artifact.exists() or artifact.is_symlink(): parser.error('Refusing an existing artifact; choose another version or output directory')
    work.mkdir(parents=True, exist_ok=True)
    output.mkdir(parents=True, exist_ok=True)
    ffmpeg = bundled_ffmpeg.build(ROOT, work, args.jobs)
    with tempfile.TemporaryDirectory(prefix='stage-', dir=work) as temporary:
        stage = Path(temporary)
        for component in COMPONENTS:
            configure_component(component, source, work, stage, args.jobs, args.testing)
        preview_cache = (work / 'build-winixpreview/CMakeCache.txt').read_text()
        if 'GHOSTSCRIPT_INCLUDE_DIR:PATH=GHOSTSCRIPT_INCLUDE_DIR-NOTFOUND' in preview_cache:
            raise RuntimeError('The full package requires Ghostscript development headers')
        root = Path(tempfile.mkdtemp(prefix='runtime-', dir=work)) / 'root'
        runtime_copy(stage, root)
        bundled_recipe = bundled_ffmpeg.install(ffmpeg, root)
        install_apparmor(root, ROOT)
        doc = root / 'usr/share/doc' / product['package']
        doc.mkdir(parents=True, exist_ok=True)
        shutil.copy2(ROOT / 'LICENSE', doc / 'LICENSE')
        shutil.copytree(ROOT / 'LICENSES', doc / 'licenses/project', dirs_exist_ok=True)
        shutil.copytree(ROOT / 'explorer-experience/vendor/kio-extras-thumbnail/LICENSES', doc / 'licenses/kde-thumbnail')
        if (source / 'LICENSES').is_dir():
            shutil.copytree(source / 'LICENSES', doc / 'licenses/kde-host')
        collect_source_notices([('host', source / 'src')] + [(name, ROOT / name) for name in
                               ('this-pc', 'ribbon', 'explorer-experience', 'context-menu', 'winixpreview')],
                               doc / 'source-notices.txt')
        shutil.copy2(source / 'packaging/debian/copyright', doc / 'copyright')
        shutil.copy2(ROOT / 'docs/licensing.md', doc / 'component-licenses.md')
        shutil.copy2(ROOT / 'docs/packaging.md', doc / 'README.packaging.md')
        manifest = work / 'build-winixpreview/calamine/Cargo.toml'
        cargo_count = collect_cargo_notices(manifest, doc / 'licenses/cargo', ROOT / 'LICENSE')
        rustc = Path(shutil.which('rustc') or '')
        if not rustc.is_file(): raise RuntimeError('rustc was not found for runtime-license collection')
        collect_rust_notices(rustc.resolve().parent.parent, doc / 'licenses/rust-runtime')
        binaries = validate_runtime(root)
        for path in binaries: run(['strip', '--strip-unneeded', path])
        binaries = validate_runtime(root)
        with tempfile.TemporaryDirectory(prefix='deps-', dir=work) as dependency_dir:
            dependencies = binary_dependencies(root, Path(dependency_dir))
        control = root / 'DEBIAN'
        control.mkdir(exist_ok=True)
        size = int(subprocess.check_output(['du', '-sk', str(root / 'usr')], text=True).split()[0])
        (control / 'control').write_text(
            f'Package: {product["package"]}\nVersion: {args.version}\nSection: utils\nPriority: optional\nArchitecture: amd64\n'
            'Maintainer: ' + maintainer['DEBFULLNAME'] +
            ' <' + maintainer['DEBEMAIL'] + '>\n' +
            'Homepage: ' + project_urls()['homepage'] + '\n' +
            f'Installed-Size: {size}\nDepends: {dependencies}\n'
            'Recommends: plasma-integration, breeze-icon-theme\n'
            'Conflicts: winixexplorer\nReplaces: winixexplorer\n'
            'Description: ' + debian_description(product))
        sums = []
        files = {}
        for path in payload_files(root):
            if path.is_file() and not path.is_symlink():
                name = str(path.relative_to(root))
                sums.append(hashlib.md5(path.read_bytes()).hexdigest() + '  ' + name)
                files[name] = digest(path)
        (control / 'md5sums').write_text('\n'.join(sums) + '\n')
        (control / 'control').chmod(0o644)
        with tempfile.TemporaryDirectory(prefix='deb-', dir=output) as package_temporary:
            complete = Path(package_temporary) / artifact.name
            run(['dpkg-deb', '--root-owner-group', '--build', root, complete])
            os.link(complete, artifact)
        receipt = {'created_utc': datetime.now(timezone.utc).isoformat(), 'package': artifact.name,
                   'version': args.version, 'distribution': 'Debian 13', 'architecture': 'amd64',
                   'release_date': release_identity['date'],
                   'product': product, 'maintainer': maintainer,
                   'bundled_ffmpeg': bundled_recipe,
                   'components': list(COMPONENTS), 'elf_count': len(binaries), 'cargo_notice_count': cargo_count,
                   'sha256': digest(artifact), 'runtime_files_sha256': files, 'installed_on_build_machine': False}
        (output / (artifact.name + '.json')).write_text(json.dumps(receipt, indent=2) + '\n')
        (output / 'SHA256SUMS').write_text(receipt['sha256'] + '  ' + artifact.name + '\n')
        print(json.dumps({key: value for key, value in receipt.items() if key != 'runtime_files_sha256'}, indent=2))


if __name__ == '__main__': main()
