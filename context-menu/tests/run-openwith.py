#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Build and run real context-menu/launch checks in disposable XDG profiles."""
from pathlib import Path
import os
import shlex
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
desktop_data = Path(os.environ.get('XDG_DATA_HOME', Path.home() / '.local/share'))
installed_library = Path(os.environ.get('WINIX_OPENWITH_LIBRARY_DIR', Path.home() / '.local/lib/winixexplorer'))
qa = Path(sys.argv[1]).resolve()
qa.mkdir(parents=True, exist_ok=True)
build = root / 'work/build-host/src/tests'
target = build / 'CMakeFiles/thispcnavigationtest.dir'
flags = {}
for line in (target / 'flags.make').read_text().splitlines():
    if line.startswith(('CXX_DEFINES = ', 'CXX_INCLUDES = ', 'CXX_FLAGS = ')):
        key, value = line.split(' = ', 1)
        flags[key] = shlex.split(value)
link = shlex.split((target / 'link.txt').read_text())
obj = qa / 'openwithcheck.o'
binary = qa / 'openwithcheck'
subprocess.run([link[0], *flags['CXX_FLAGS'], *flags['CXX_DEFINES'], *flags['CXX_INCLUDES'],
                '-c', str(Path(__file__).with_name('openwithcheck.cpp')), '-o', str(obj)], check=True)
args = [a for a in link if not a.endswith(('thispcnavigationtest.cpp.o', 'mocs_compilation.cpp.o'))]
args.insert(args.index('-o'), str(obj))
args[args.index('-o') + 1] = str(binary)
if os.environ.get('WINIX_OPENWITH_COMPAT_OBJECT'):
    args.insert(args.index('-o'), str(Path(os.environ['WINIX_OPENWITH_COMPAT_OBJECT']).resolve()))
if os.environ.get('WINIX_OPENWITH_BASELINE'):
    original = Path(os.environ['WINIX_OPENWITH_BASELINE']).resolve()
    old_obj = qa/'original-contextmenu.o'
    host_flags = {}
    for line in (root/'work/build-host/src/CMakeFiles/winixexplorerstatic.dir/flags.make').read_text().splitlines():
        if line.startswith(('CXX_DEFINES = ', 'CXX_INCLUDES = ', 'CXX_FLAGS = ')):
            key, value = line.split(' = ', 1)
            host_flags[key] = shlex.split(value)
    subprocess.run([link[0], *host_flags['CXX_FLAGS'], *host_flags['CXX_DEFINES'], *host_flags['CXX_INCLUDES'],
                    '-c', str(original), '-o', str(old_obj)], check=True)
    args.insert(args.index('-o'), str(old_obj))
subprocess.run(args, cwd=build, check=True)
failed = False
scenarios = sys.argv[2:] or ['multi', 'sole', 'suggested', 'none', 'folder', 'multiple', 'mixed-common', 'mixed-different']
for scenario in scenarios:
    with tempfile.TemporaryDirectory(prefix='winix-openwith-') as temp:
        p = Path(temp)
        env = os.environ.copy()
        for name in ('config', 'data', 'cache', 'state'):
            (p/name).mkdir()
            env[f'XDG_{name.upper()}_HOME'] = str(p/name)
        menus = p / 'config/menus'
        menus.mkdir()
        (menus / 'winix-test-applications.menu').write_bytes((root / 'tools/fixtures/winix-test-applications.menu').read_bytes())
        env['XDG_MENU_PREFIX'] = 'winix-test-'
        for key in ('LD_PRELOAD', 'LD_LIBRARY_PATH', 'WINIXEXPLORER_DESKTOP_CONFIG_HOME', 'WINIXEXPLORER_DESKTOP_DATA_HOME'):
            env.pop(key, None)
        if os.environ.get('WINIX_OPENWITH_INSTALLED'):
            env['LD_LIBRARY_PATH'] = str(installed_library)
        apps = p/'data/applications'
        apps.mkdir()
        marker = p/'opened.json'
        recorder = p/'record.py'
        recorder.write_text('import json, sys\nfrom pathlib import Path\nPath(sys.argv[1]).write_text(json.dumps(sys.argv[2:]))\n')
        associations = ['text/plain', 'image/png', 'inode/directory']
        desktop_ids = ['qa-default.desktop', 'qa-other.desktop', 'org.winix.Explorer.desktop']
        for desktop, name in zip(desktop_ids, ['QA Default', 'QA Other', 'QA Explorer']):
            types = associations if desktop != 'org.winix.Explorer.desktop' else ['inode/directory']
            if scenario == 'sole' and desktop == 'qa-other.desktop':
                continue
            (apps/desktop).write_text('[Desktop Entry]\nType=Application\nName='+name+'\nIcon=text-x-generic\n'
                                      +'MimeType='+';'.join(types)+';\n'
                                      +f'Exec=/usr/bin/python3 {recorder} {marker} %F\n')
        removed = sorted({file.name for directory in ['/usr/local/share', '/usr/share', desktop_data]
                          for file in (Path(directory)/'applications').rglob('*.desktop')} - set(desktop_ids))
        defaults, added = {}, {}
        for mime in associations:
            default = 'org.winix.Explorer.desktop' if mime == 'inode/directory' else 'qa-default.desktop'
            if scenario == 'mixed-different' and mime == 'image/png': default = 'qa-other.desktop'
            defaults[mime] = default+';'
            added[mime] = default+';'+('qa-other.desktop;' if default != 'qa-other.desktop' and scenario != 'sole' else '')
        if scenario == 'none':
            associations.append('application/octet-stream')
            defaults['application/octet-stream'] = ''
            added['application/octet-stream'] = ''
            removed.extend(desktop_ids)
        mimeapps = '' if scenario == 'suggested' else '[Default Applications]\n'+''.join(f'{m}={v}\n' for m,v in defaults.items())
        mimeapps += '\n[Added Associations]\n'+''.join(f'{m}={v}\n' for m,v in added.items())
        mimeapps += '\n[Removed Associations]\n'+''.join(f'{m}={";".join(removed)};\n' for m in associations)
        (p/'config/mimeapps.list').write_text(mimeapps)
        if scenario != 'suggested':
            (p/'config/kde-mimeapps.list').write_text('[Default Applications]\n'+''.join(f'{m}={v}\n' for m,v in defaults.items()))
        (p/'config/kdeglobals').write_bytes(Path('/usr/share/color-schemes/BreezeLight.colors').read_bytes())
        env.update(QT_QPA_PLATFORM=os.environ.get('QT_QPA_PLATFORM', 'offscreen'), QT_QPA_PLATFORMTHEME='kde',
                   QT_PLUGIN_PATH=os.pathsep.join(str(root/path) for path in ['work/install-context-menu/plugins', 'work/install-explorer-experience/plugins']),
                   XDG_DATA_DIRS=str(root/'work/install-context-menu/share')+':/usr/local/share:/usr/share',
                   XDG_CONFIG_DIRS='/etc/xdg', LANGUAGE='en', LANG='C.UTF-8', LC_ALL='C.UTF-8',
                   WINIX_OPENWITH_CASE=scenario, WINIX_OPENWITH_MARKER=str(marker),
                   WINIX_OPENWITH_SHOT=str(qa/(scenario+'.png')))
        (p/'config/appearance').write_text('[Appearance]\nMode='+os.environ.get('WINIX_OPENWITH_THEME', 'Dark')+'\n')
        env['WINIX_COLOR_CONFIG'] = str(p/'config/appearance')
        # Launch only fixture desktop entries, never the user's actual applications.
        if scenario not in ('none', 'mixed-different'): env['WINIX_OPENWITH_ACTIVATE'] = '1'
        if os.environ.get('WINIX_OPENWITH_NATIVE'): env.pop('WINIX_OPENWITH_ACTIVATE', None)
        if scenario == 'mixed-different': env['WINIX_OPENWITH_ACTIVATE'] = '1'
        with (qa/(scenario+'.log')).open('w') as log:
            result = subprocess.run(['dbus-run-session', '--', str(binary)], env=env, stdout=log, stderr=subprocess.STDOUT, timeout=90)
        failed |= bool(result.returncode)
        summary = '\n'.join(line for line in (qa/(scenario+'.log')).read_text().splitlines() if line.startswith(('PASS', 'FAIL', 'applications', 'failures')))
        print(scenario, result.returncode, summary, sep='\n', flush=True)
raise SystemExit(int(failed))
