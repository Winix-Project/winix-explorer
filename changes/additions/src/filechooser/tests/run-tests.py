#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Run chooser tests on private buses, with no desktop service activation."""
import argparse
import os
from pathlib import Path
import selectors
import shutil
import signal
import subprocess
import tempfile
from xml.sax.saxutils import escape


def run_case(program, environment, output, session_config, arguments=()):
    with output.open('w') as log:
        process = subprocess.Popen(['dbus-run-session', '--config-file=' + str(session_config), '--', str(program), *arguments],
                                   env=environment, cwd=output.parent, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        try:
            result = process.wait(timeout=180)
        finally:
            try:
                os.killpg(process.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
        if result:
            raise RuntimeError(f'{program.name} failed; see {output}')
    print(f'{program.name}: passed ({output})', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build-dir', type=Path, required=True)
    parser.add_argument('--output-dir', type=Path)
    parser.add_argument('--unit-only', action='store_true')
    parser.add_argument('--qt-plugin-dir', type=Path)
    parser.add_argument('--winix-plugin-dir', type=Path, action='append', default=[], help='Existing Winix plugin root; requires Ribbon/search/preview UI checks')
    parser.add_argument('--xvfb', default=shutil.which('Xvfb'))
    parser.add_argument('--python-path', type=Path)
    parser.add_argument('--browser')
    parser.add_argument('--virt-manager', action='store_true', help='Also exercise the installed virt-manager Browse Local helper')
    parser.add_argument('--host-regressions', action='store_true')
    parser.add_argument('--provider', type=Path, help='Installed provider to exercise through D-Bus activation')
    args = parser.parse_args()
    build = args.build_dir.resolve()
    output = (args.output_dir or build / 'filechooser-qa').resolve()
    output.mkdir(parents=True, exist_ok=True)
    source = Path(__file__).resolve().parent
    with tempfile.TemporaryDirectory(prefix='winix-chooser-tests-') as temporary:
        profile = Path(temporary)
        environment = os.environ.copy()
        for key in list(environment):
            if key.startswith(('WINIXEXPLORER_DESKTOP_', 'DBUS_', 'XDG_')) or key in ('LD_PRELOAD', 'LD_LIBRARY_PATH', 'QT_QPA_PLATFORMTHEME', 'QT_PLUGIN_PATH', 'DISPLAY', 'WAYLAND_DISPLAY', 'GTK_USE_PORTAL'):
                environment.pop(key, None)
        environment.update(HOME=str(profile), XDG_CURRENT_DESKTOP='KDE', QT_QPA_PLATFORM='offscreen', QT_QPA_PLATFORMTHEME='kde', NO_AT_BRIDGE='1',
                           DBUS_SYSTEM_BUS_ADDRESS='unix:path=/nonexistent', LC_ALL='C.UTF-8', LANGUAGE='en')
        for name in ('config', 'data', 'cache', 'state', 'runtime'):
            directory = profile / name; directory.mkdir(mode=0o700)
            environment['XDG_' + name.upper() + ('_DIR' if name == 'runtime' else '_HOME')] = str(directory)
        # QtTest redirects GenericConfigLocation below HOME/.qttest.
        for config_root in (profile / 'config', profile / '.qttest/config'):
            menus = config_root / 'menus'
            menus.mkdir(parents=True, exist_ok=True)
            (menus / 'applications.menu').write_text('<Menu><Name>Applications</Name><DefaultAppDirs/><Include><All/></Include></Menu>\n')
        environment['XDG_CONFIG_DIRS'] = str(profile / 'system-config')
        environment['XDG_DATA_DIRS'] = str(build / 'share') + ':/usr/local/share:/usr/share'
        plugin_paths = [str(p.resolve()) for p in args.winix_plugin_dir]
        plugin_paths.append(str(build / 'lib/winixexplorer/plugins'))
        if args.qt_plugin_dir:
            plugin_paths.append(str(args.qt_plugin_dir.resolve()))
        environment['QT_PLUGIN_PATH'] = os.pathsep.join(plugin_paths)
        if args.winix_plugin_dir:
            environment['WINIX_CHOOSER_REQUIRE_UI'] = '1'
        run_case(build / 'bin/winixchoosertest', environment, output / 'unit.log', source / 'session.conf')
        run_case(build / 'bin/winixchoosersettingstest', environment, output / 'settings.log', source / 'session.conf')
        if args.host_regressions:
            for name in ('defaultsettingstest', 'winixcopysettingspagetest', 'detailsheadertest', 'thispcnavigationtest'):
                run_case(build / ('bin/' + name), environment, output / (name + '.log'), source / 'session.conf')
            run_case(build / 'bin/kfileitemmodeltest', environment, output / 'model-filters.log', source / 'session.conf', ('testNameFilter', 'testRefreshFilteredItems', 'testChangeRolesForFilteredItems'))
        if args.unit_only:
            return
        if not args.xvfb:
            raise RuntimeError('Xvfb is required for isolated native GTK/Qt/browser tests.')
        with (output / 'xvfb.log').open('w') as log:
            server = subprocess.Popen([args.xvfb, '-displayfd', '1', '-screen', '0', '1280x900x24', '-nolisten', 'tcp'], stdout=subprocess.PIPE, stderr=log)
            try:
                selector = selectors.DefaultSelector(); selector.register(server.stdout, selectors.EVENT_READ)
                if not selector.select(timeout=10):
                    raise RuntimeError('Xvfb did not start.')
                display = server.stdout.readline().decode().strip()
                if not display.isdigit():
                    raise RuntimeError('Xvfb did not return a display number.')
                environment['DISPLAY'] = ':' + display
                environment['QT_QPA_PLATFORM'] = 'xcb'
                environment['GDK_BACKEND'] = 'x11'
                portal_directory = profile / 'portals'
                portal_directory.mkdir()
                installed_prefix = args.provider.resolve().parent.parent if args.provider else None
                descriptor = installed_prefix / 'share/xdg-desktop-portal/portals/winix.portal' if installed_prefix else source.parent / 'winix.portal'
                shutil.copy2(descriptor, portal_directory / 'winix.portal')
                (portal_directory / 'kde-portals.conf').write_text('[preferred]\ndefault=winix\n')
                environment['XDG_DESKTOP_PORTAL_DIR'] = str(portal_directory)
                if args.python_path:
                    environment['PYTHONPATH'] = str(args.python_path.resolve())
                if args.browser:
                    environment['WINIX_CHOOSER_TEST_BROWSER'] = args.browser
                if args.virt_manager:
                    if not Path('/usr/share/virt-manager/virtManager/error.py').is_file():
                        raise RuntimeError('The installed virt-manager helper was not found.')
                    environment['WINIX_CHOOSER_TEST_VIRT_MANAGER'] = '1'
                portal_config = profile / 'config/xdg-desktop-portal/kde-portals.conf'
                portal_config.parent.mkdir(); portal_config.write_text('[preferred]\ndefault=winix\n')
                services = profile / 'services'; services.mkdir()
                executable = str((args.provider or build / 'bin/winixexplorer-filechooser').resolve()).replace('\\', '\\\\').replace('"', '\\"')
                service_name = 'org.freedesktop.impl.portal.desktop.winix.service'
                if installed_prefix:
                    shutil.copy2(installed_prefix / 'share/dbus-1/services' / service_name, services / service_name)
                else:
                    (services / service_name).write_text('[D-BUS Service]\nName=org.freedesktop.impl.portal.desktop.winix\nExec="' + executable + '"\n')
                bus_config = profile / 'native-session.conf'
                bus_config.write_text((source / 'session.conf').read_text().replace('</busconfig>', '<servicedir>' + escape(str(services)) + '</servicedir>\n</busconfig>'))
                run_case(build / 'bin/winixchoosernativetest', environment, output / 'native.log', bus_config)
            finally:
                server.terminate()
                try:
                    server.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    server.kill(); server.wait()


if __name__ == '__main__':
    main()
