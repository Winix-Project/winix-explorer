# SPDX-License-Identifier: GPL-3.0-or-later
"""Shared installed runtime checks in a disposable ordinary-user profile."""
import json
import os
from pathlib import Path
import signal
import subprocess
import tempfile
import time

from debian_package import ADDONS
from release_config import product_metadata


def check_runtime(names, version, architecture, output):
    if os.geteuid() == 0:
        raise ValueError("Run the application check as an ordinary desktop user")
    product = product_metadata()
    sandbox = subprocess.check_output(['/usr/libexec/winixpreview/winixpreview-bwrap', '--version'], text=True).strip()
    if sandbox != 'bubblewrap 0.13.1':
        raise RuntimeError('Unexpected private sandbox version: ' + sandbox)
    public_command = Path('/usr/bin/winix-explorer')
    if not public_command.is_symlink() or public_command.resolve() != Path('/usr/bin/winixexplorer'):
        raise RuntimeError('Public winix-explorer command is missing or has an unexpected target')
    desktop = Path('/usr/share/applications/org.winix.Explorer.desktop').read_text()
    if 'Exec=winix-explorer %u' not in desktop.splitlines():
        raise RuntimeError('Desktop launcher does not use the public winix-explorer command')
    binaries = []
    for name in names:
        path = Path(name)
        if path.is_file() and not path.is_symlink():
            with path.open('rb') as handle: header = handle.read(4)
            if header == b'\x7fELF':
                result = subprocess.run(['ldd', name], capture_output=True, text=True, check=True)
                if 'not found' in result.stdout + result.stderr:
                    raise RuntimeError('Unresolved dependency: ' + name)
                binaries.append(name)
    expected = {f'/usr/lib/winixexplorer/plugins/winixexplorer/{name}.so' for name in ADDONS}
    loaded = set()
    output.parent.mkdir(parents=True, exist_ok=True)
    log_path = output.with_suffix('.log')
    with tempfile.TemporaryDirectory(prefix='winix-installed-smoke-') as temporary:
        profile = Path(temporary)
        runtime = profile / 'runtime'
        runtime.mkdir(mode=0o700)
        config = profile / 'config'
        (config / 'menus').mkdir(parents=True)
        (config / 'menus/applications.menu').write_text((Path(__file__).parent / 'fixtures/winix-test-applications.menu').read_text())
        (config / 'kdeglobals').write_text('[Icons]\nTheme=breeze\n')
        env = {'PATH': '/usr/local/bin:/usr/bin:/bin', 'HOME': str(profile), 'LANG': 'en_US.UTF-8',
               'XDG_CONFIG_HOME': str(config), 'XDG_DATA_HOME': str(profile / 'data'),
               'XDG_CACHE_HOME': str(profile / 'cache'), 'XDG_RUNTIME_DIR': str(runtime),
               'XDG_DATA_DIRS': '/usr/local/share:/usr/share', 'XDG_CONFIG_DIRS': '/etc/xdg',
               'QT_QPA_PLATFORM': 'offscreen', 'QT_QUICK_BACKEND': 'software', 'KDE_FULL_SESSION': 'true'}
        for executable in ('winix-explorer', 'winixpreview', 'winixpreview-inspect'):
            subprocess.run(['/usr/bin/' + executable, '--help'], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, check=True, timeout=15)
        authors = subprocess.check_output(['/usr/bin/winix-explorer', '--author'], env=env, text=True, stderr=subprocess.PIPE, timeout=15)
        license_text = subprocess.check_output(['/usr/bin/winix-explorer', '--license'], env=env, text=True, stderr=subprocess.PIPE, timeout=15)
        if product['developer'] not in authors or 'abrt2551@gmail.com' not in authors or 'Felix Ernst' not in authors:
            raise RuntimeError('Installed author metadata is missing the founder or upstream attribution')
        if product['license'] != 'GPL-3.0-or-later' or 'Version 3' not in license_text:
            raise RuntimeError('Installed application does not report the GPL version 3 license')
        with log_path.open('w') as log:
            process = subprocess.Popen(['dbus-run-session', '--config-file',
                                        str(Path(__file__).parent / 'fixtures/session.conf'),
                                        '--', '/usr/bin/winix-explorer', '--new-window', 'thispc:/'],
                                       env=env, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
            try:
                deadline = time.monotonic() + 15
                while time.monotonic() < deadline:
                    if process.poll() is not None:
                        raise RuntimeError('Explorer exited during installed application check; see ' + str(log_path))
                    for proc in Path('/proc').glob('[0-9]*'):
                        try:
                            if proc.joinpath('exe').readlink() != Path('/usr/bin/winixexplorer'):
                                continue
                            maps = proc.joinpath('maps').read_text()
                            loaded.update(name for name in expected if name in maps)
                        except (FileNotFoundError, PermissionError, ProcessLookupError):
                            continue
                    if loaded == expected: break
                    time.sleep(0.2)
                if loaded != expected: raise RuntimeError('Addons not loaded: ' + ', '.join(sorted(expected - loaded)))
                time.sleep(2)
                if process.poll() is not None: raise RuntimeError('Explorer exited after addon loading')
            finally:
                if process.poll() is None:
                    os.killpg(process.pid, signal.SIGTERM)
                    try: process.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        os.killpg(process.pid, signal.SIGKILL)
                        process.wait()
    receipt = {'version': version, 'architecture': architecture, 'elf_dependencies_checked': len(binaries),
               'loaded_addons': sorted(loaded), 'profile': 'disposable', 'display': 'offscreen',
               'native_desktop_tested': False, 'privileged_storage_tested': False, 'sandbox_runtime_tested': False,
               'founder': product['developer'], 'license': product['license'], 'upstream_authors_retained': True,
               'package_name': product['package'], 'public_command': 'winix-explorer', 'desktop_command_verified': True}
    output.write_text(json.dumps(receipt, indent=2) + '\n')
    print(json.dumps(receipt, indent=2))
    return receipt
