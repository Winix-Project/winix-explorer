#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Build and stage independent components without changing the desktop or system."""
import argparse
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parent.parent
ORDER = ('host', 'explorer-experience', 'this-pc', 'ribbon', 'context-menu', 'winixpreview', 'winixpreview-plugin')

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--components', nargs='+', choices=(*ORDER, 'all'), default=['all'])
    p.add_argument('--work-dir', type=Path, default=ROOT / 'work')
    p.add_argument('--source-dir', type=Path, default=ROOT / 'work/source')
    p.add_argument('--jobs', type=int, default=min(4, os.cpu_count() or 1))
    p.add_argument('--no-tests', action='store_true')
    p.add_argument('--cmake-prefix', help='Optional development dependency prefix list')
    args = p.parse_args()
    if args.jobs < 1: p.error('--jobs must be positive')
    selected = set(ORDER if 'all' in args.components else args.components)
    if 'winixpreview-plugin' in selected: selected.add('winixpreview')
    source = args.source_dir.resolve()
    if selected & {'host', 'this-pc'} and not (source / 'CMakeLists.txt').is_file():
        p.error('Reconstruct the host first: python3 tools/reconstruct-host.py --download')
    work = args.work_dir.resolve()
    for component in ORDER:
        if component not in selected: continue
        src = source if component == 'host' else ROOT / ('winixpreview/integrations/winixexplorer' if component == 'winixpreview-plugin' else component)
        build, prefix = work / ('build-' + component), work / ('install-' + component)
        configure = ['cmake', '-S', str(src), '-B', str(build), '-DCMAKE_BUILD_TYPE=Release',
                     '-DBUILD_TESTING=' + ('OFF' if args.no_tests else 'ON'), '-DCMAKE_INSTALL_PREFIX=' + str(prefix),
                     '-DKDE_INSTALL_LIBEXECDIR=' + ('/usr/libexec' if component == 'this-pc' else 'libexec')]
        prefixes = [args.cmake_prefix] if args.cmake_prefix else []
        if component != 'host': configure.append('-DKDE_INSTALL_QTPLUGINDIR=plugins')
        if component == 'this-pc': configure.append('-DWINIXEXPLORER_SOURCE_DIR=' + str(source))
        if component == 'winixpreview': prefixes.insert(0, str(work / 'install-explorer-experience'))
        if component == 'winixpreview-plugin':
            preview_prefix = work / 'install-winixpreview'
            prefixes.insert(0, str(preview_prefix))
            cache = (work / 'build-winixpreview/CMakeCache.txt').read_text()
            libdir = next((line.split('=', 1)[1] for line in cache.splitlines()
                           if line.startswith(('CMAKE_INSTALL_LIBDIR:PATH=', 'CMAKE_INSTALL_LIBDIR:STRING='))), 'lib')
            configure.append('-DCMAKE_INSTALL_RPATH=' + str(preview_prefix / libdir))
        if prefixes: configure.append('-DCMAKE_PREFIX_PATH=' + ';'.join(prefixes))
        print('\nBuilding ' + component, flush=True)
        subprocess.run(configure, check=True)
        subprocess.run(['cmake', '--build', str(build), '--parallel', str(args.jobs)], check=True)
        install = ['cmake', '--install', str(build)]
        if component in ('this-pc', 'ribbon', 'explorer-experience', 'context-menu'):
            install += ['--component', {'this-pc': 'ThisPc', 'ribbon': 'Ribbon', 'explorer-experience': 'ExplorerExperience', 'context-menu': 'ContextMenu'}[component]]
        subprocess.run(install, check=True)

if __name__ == '__main__': main()
