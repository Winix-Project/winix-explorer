# SPDX-License-Identifier: GPL-3.0-or-later
"""Build a pinned, decode-only FFmpeg runtime without distribution codec ABIs."""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import shlex
import subprocess
import tarfile
import urllib.request


def build_environment():
    # RPM exports LTO flags even when FFmpeg's LTO configure mode is disabled.
    # This loses inline-assembly constants (mask24l/mask24b) in libswscale.
    # Keep optimization/hardening while leaving this private build non-LTO.
    environment = dict(os.environ)
    for name in ('CFLAGS', 'CXXFLAGS', 'LDFLAGS'):
        flags = shlex.split(environment.get(name, ''))
        environment[name] = shlex.join(flag for flag in flags
            if not re.fullmatch(r'-f(?:no-)?lto(?:=.*)?|-f(?:no-)?fat-lto-objects', flag))
    return environment


def build(repository, work, jobs):
    recipe = json.loads((repository / 'tools/bundled-ffmpeg.json').read_text())
    directory = work / 'bundled-ffmpeg'
    directory.mkdir(exist_ok=True)
    archive = directory / ('ffmpeg-' + recipe['version'] + '.tar.xz')
    if not archive.is_file():
        temporary = archive.with_suffix('.download')
        with urllib.request.urlopen(recipe['url'], timeout=90) as response, temporary.open('wb') as target:
            shutil.copyfileobj(response, target)
        temporary.rename(archive)
    actual = hashlib.file_digest(archive.open('rb'), 'sha256').hexdigest()
    if archive.is_symlink() or actual != recipe['sha256']:
        raise ValueError('Bundled FFmpeg source checksum mismatch')
    source = directory / ('ffmpeg-' + recipe['version'])
    if not source.exists():
        with tarfile.open(archive) as contents:
            contents.extractall(directory, filter='data')
    prefix = directory / 'install'
    flags = ['--prefix=' + str(prefix), '--libdir=' + str(prefix / 'lib'), *recipe['configure']]
    environment = build_environment()
    compiler_flags = {name: environment.get(name, '') for name in ('CFLAGS', 'CXXFLAGS', 'LDFLAGS')}
    fingerprint = json.dumps({'recipe': recipe, 'flags': flags, 'compiler_flags': compiler_flags}, sort_keys=True)
    stamp = directory / 'recipe.json'
    if not stamp.is_file() or stamp.read_text() != fingerprint:
        if (source / 'ffbuild/config.mak').is_file():
            subprocess.run(['make', 'distclean'], cwd=source, env=environment, check=True)
        subprocess.run([str(source / 'configure'), *flags], cwd=source, env=environment, check=True)
        stamp.write_text(fingerprint)
    subprocess.run(['make', '-j' + str(jobs)], cwd=source, env=environment, check=True)
    subprocess.run(['make', 'install-libs'], cwd=source, env=environment, check=True)
    return recipe, source, prefix, archive


def install(bundle, root):
    recipe, source, prefix, archive = bundle
    destination = root / recipe['install_directory'].lstrip('/')
    destination.mkdir(parents=True, exist_ok=True)
    for soname in recipe['sonames']:
        library = (prefix / 'lib' / soname).resolve(strict=True)
        if not library.is_relative_to(prefix):
            raise ValueError('FFmpeg library escaped its build prefix')
        # One file per SONAME; no global ldconfig registration or SDK symlinks.
        shutil.copyfile(library, destination / soname)
        (destination / soname).chmod(0o644)
        # Each DSO also resolves its own private siblings when inspected alone.
        subprocess.run(['patchelf', '--set-rpath', recipe['install_directory'],
                        str(destination / soname)], check=True)
        dynamic = subprocess.check_output(['readelf', '-d', str(destination / soname)], text=True)
        needed = re.findall(r'\(NEEDED\).*?\[(.*?)\]', dynamic)
        allowed = {*recipe['sonames'], 'libc.so.6', 'libm.so.6', 'libdav1d.so.7',
                   'libz.so.1', 'libbz2.so.1.0', 'libbz2.so.1', 'liblzma.so.5', 'libpthread.so.0', 'libdl.so.2'}
        if set(needed) - allowed:
            raise ValueError('Unexpected bundled FFmpeg dependency: ' + repr(needed))
    doc = root / 'usr/share/doc/winix-explorer/bundled-ffmpeg'
    doc.mkdir(parents=True, exist_ok=True)
    # Supply the complete corresponding library source in the same package.
    shutil.copyfile(archive, doc / archive.name)
    for name in ('COPYING.LGPLv2.1', 'COPYING.LGPLv3', 'LICENSE.md'):
        shutil.copyfile(source / name, doc / name)
    (doc / 'build-recipe.json').write_text(json.dumps(recipe, indent=2) + '\n')
    (doc / 'README').write_text(
        'Private FFmpeg libraries for the Winix Preview worker only.\n'
        'Winix must rebuild these libraries for upstream security updates.\n'
        'The system FFmpeg installation is independent. No ldconfig registration.\n'
        'Complete unmodified source and configure flags are included here.\n'
        'Build prerequisites: C compiler, make, nasm, pkg-config and development\n'
        'headers for dav1d, zlib, bzip2 and xz. Unpack, run ./configure with\n'
        'the flags in build-recipe.json plus --prefix=/chosen/prefix, then make.\n'
        'Packaging uses patchelf to set each library RUNPATH to install_directory.\n'
        'The shared libraries can be rebuilt and replaced independently.\n')
    return recipe
