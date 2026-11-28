#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Opt-in file chooser routing. Atomic, user-local changes with owned rollback."""
import argparse
import configparser
import fcntl
import json
import os
from pathlib import Path
import re
import stat
import shlex
import tempfile

KEY = 'org.freedesktop.impl.portal.FileChooser'
PROVIDER = 'winix'
VIRT_MANAGER_PREFIX = '/usr/bin/env GTK_USE_PORTAL=1 '


def route_virt_manager_launcher(text, enabled):
    """Change only the main desktop entry's Exec, retaining names and actions."""
    if enabled:
        entry = parse(text)
        if entry.getboolean('Desktop Entry', 'DBusActivatable', fallback=False):
            raise ValueError('The custom Virtual Machine Manager launcher uses D-Bus activation.')
        if not entry.get('Desktop Entry', 'Exec', fallback='').strip():
            raise ValueError('The Virtual Machine Manager launcher has no executable.')
    group = None
    output = []
    for line in text.splitlines(keepends=True):
        match = re.match(r'^\s*\[([^]]+)\]\s*$', line.rstrip('\r\n'))
        if match:
            group = match.group(1)
        command = re.match(r'^(\s*Exec\s*=)([^\r\n]*)(\r?\n)?$', line)
        if group == 'Desktop Entry' and command:
            value = command.group(2)
            if enabled and not value.startswith(VIRT_MANAGER_PREFIX):
                value = VIRT_MANAGER_PREFIX + value
            elif not enabled and value.startswith(VIRT_MANAGER_PREFIX):
                value = value[len(VIRT_MANAGER_PREFIX):]
            line = command.group(1) + value + (command.group(3) or '')
        output.append(line)
    return ''.join(output)


def desktop_environment():
    for category in ('CONFIG', 'DATA', 'CACHE', 'STATE'):
        for suffix in ('HOME', 'DIRS'):
            key = f'WINIXEXPLORER_DESKTOP_{category}_{suffix}'
            if key in os.environ:
                os.environ[f'XDG_{category}_{suffix}'] = os.environ[key]


def checked(path):
    """Refuse symlink ancestors and files not owned by this user."""
    path = Path(path)
    if not path.is_absolute():
        raise ValueError('Configuration paths must be absolute.')
    for ancestor in reversed([path, *path.parents]):
        if ancestor.is_symlink():
            raise ValueError('Refusing a symbolic-link configuration path.')
    if path.exists():
        details = path.stat()
        if not stat.S_ISREG(details.st_mode) or details.st_uid != os.getuid():
            raise ValueError('Configuration is not a regular file owned by this user.')
        if details.st_size > 1024 * 1024:
            raise ValueError('Configuration file is too large.')
    return path


def atomic(path, text):
    checked(path)
    path.parent.mkdir(parents=True, exist_ok=True, mode=0o700)
    mode = stat.S_IMODE(path.stat().st_mode) if path.exists() else 0o600
    fd, temporary = tempfile.mkstemp(prefix='.winix-', dir=path.parent)
    try:
        with os.fdopen(fd, 'w') as stream:
            os.fchmod(stream.fileno(), mode & 0o666)
            stream.write(text)
            stream.flush()
            os.fsync(stream.fileno())
        checked(path)
        os.replace(temporary, path)
        directory = os.open(path.parent, os.O_RDONLY | os.O_DIRECTORY)
        try:
            os.fsync(directory)
        finally:
            os.close(directory)
    finally:
        Path(temporary).unlink(missing_ok=True)


def parse(text):
    parser = configparser.ConfigParser(interpolation=None, delimiters=('=',), strict=True)
    parser.optionxform = str
    parser.read_string(text)
    return parser


def preference(text):
    return parse(text).get('preferred', KEY, fallback=None)


def set_preference(text, value):
    parse(text)  # Fail before editing malformed or duplicate configuration.
    lines = text.splitlines(keepends=True)
    group = None
    output = []
    inserted = False
    for line in lines:
        match = re.match(r'^\s*\[([^]]+)\]\s*(?:[#;].*)?$', line.rstrip('\r\n'))
        if match:
            if group == 'preferred' and not inserted and value is not None:
                if output and not output[-1].endswith('\n'):
                    output[-1] += '\n'
                output.append(f'{KEY}={value}\n')
                inserted = True
            group = match.group(1)
        if group == 'preferred' and re.match(r'^\s*' + re.escape(KEY) + r'\s*=', line):
            if not inserted and value is not None:
                output.append(f'{KEY}={value}\n')
                inserted = True
            continue
        output.append(line)
    if value is not None and not inserted:
        if output and not output[-1].endswith('\n'):
            output[-1] += '\n'
        if group != 'preferred':
            output.append('\n[preferred]\n')
        output.append(f'{KEY}={value}\n')
    return ''.join(output)


class Integration:
    def __init__(self):
        home = Path.home()
        self.config = Path(os.environ.get('XDG_CONFIG_HOME', home / '.config'))
        self.data = Path(os.environ.get('XDG_DATA_HOME', home / '.local/share'))
        self.state_dir = Path(os.environ.get('XDG_STATE_HOME', home / '.local/state')) / 'winixexplorer/filechooser'
        self.state_file = self.state_dir / 'integration.json'
        desktops = [v.lower() for v in os.environ.get('XDG_CURRENT_DESKTOP', '').split(':') if re.fullmatch(r'[A-Za-z0-9_-]+', v)]
        self.names = [f'{name}-portals.conf' for name in desktops] + ['portals.conf']
        self.target = self.config / 'xdg-desktop-portal' / self.names[0]
        self.env_file = self.config / 'environment.d/60-winix-filechooser.conf'
        self.plasma_file = self.config / 'plasma-workspace/env/winix-filechooser.sh'
        self.vm_launcher = self.data / 'applications/virt-manager.desktop'

    def virt_manager_launcher(self):
        if checked(self.vm_launcher).exists():
            return self.vm_launcher.read_text()
        for root in os.environ.get('XDG_DATA_DIRS', '/usr/local/share:/usr/share').split(':'):
            if not Path(root).is_absolute():
                continue
            candidate = Path(root) / 'applications/virt-manager.desktop'
            if candidate.is_file():
                if candidate.stat().st_size > 1024 * 1024:
                    raise ValueError('The Virtual Machine Manager launcher is too large.')
                return candidate.read_text()
        return None

    def effective(self):
        roots = [self.config, *map(Path, os.environ.get('XDG_CONFIG_DIRS', '/etc/xdg').split(':')),
                 Path('/etc'), self.data, *map(Path, os.environ.get('XDG_DATA_DIRS', '/usr/local/share:/usr/share').split(':'))]
        for root in roots:
            for name in self.names:
                candidate = root / 'xdg-desktop-portal' / name
                if candidate.is_file():
                    if candidate.stat().st_size > 1024 * 1024:
                        raise ValueError('Portal configuration is too large.')
                    value = candidate.read_text()
                    parse(value)
                    return value
        raise ValueError('No desktop portal configuration was found. Install a portal backend first.')

    def read_state(self):
        checked(self.state_file)
        return json.loads(self.state_file.read_text()) if self.state_file.exists() else {'enabled': False, 'toolkits': False, 'files': {}}

    def save_state(self, state):
        atomic(self.state_file, json.dumps(state, indent=2) + '\n')

    def status(self):
        state = self.read_state()
        active = False
        if state.get('enabled'):
            path = checked(Path(state['target']))
            active = path.exists() and preference(path.read_text()) == PROVIDER
        return {'ok': True, 'enabled': active, 'toolkits': active and state.get('toolkits', False),
                'restart_required': bool(state.get('enabled')), 'managed': bool(state.get('enabled'))}

    def own_file(self, state, path, content):
        path = checked(path)
        key = str(path)
        if key not in state['files']:
            state['files'][key] = {'before': path.read_text() if path.exists() else None, 'applied': content}
        else:
            entry = state['files'][key]
            current = path.read_text() if path.exists() else None
            if current != entry['applied']:
                if path != self.target:
                    raise ValueError('A routing file was changed elsewhere. Disable the integration and review it before enabling it again.')
                if current is not None and preference(current) != PROVIDER:
                    entry['before'] = current
                    entry['edited'] = False
                else:
                    entry['edited'] = True
            state['files'][key]['applied'] = content
        # Journal the rollback before publishing each write.
        self.save_state(state)
        atomic(path, content)

    def restore_file(self, state, path, portal=False):
        path = checked(path)
        entry = state['files'][str(path)]
        current = path.read_text() if path.exists() else None
        if current == entry['applied'] and not entry.get('edited'):
            if entry['before'] is None:
                path.unlink(missing_ok=True)
            else:
                atomic(path, entry['before'])
        elif portal and current is not None and preference(current) == PROVIDER:
            old = preference(entry['before']) if entry['before'] is not None else None
            atomic(path, set_preference(current, old))
        elif path == self.vm_launcher and current is not None:
            # Retain later launcher edits, removing only the exact prefix we own.
            atomic(path, route_virt_manager_launcher(current, False))
        elif not portal and current is not None:
            # Remove only our unchanged routing assignments, retaining comments,
            # other variables, and a replacement value set by another program.
            applied_lines = entry['applied'].splitlines()
            previous_lines = (entry['before'] or '').splitlines()
            output = []
            for line in current.splitlines(keepends=True):
                stripped = line.rstrip('\r\n')
                assignment = re.match(r'^(?:export )?(GTK_USE_PORTAL|QT_QPA_PLATFORMTHEME|QT_PLUGIN_PATH)=', stripped)
                if assignment and stripped in applied_lines:
                    old = next((value for value in previous_lines if re.match(r'^(?:export )?' + assignment.group(1) + '=', value)), None)
                    if old is not None:
                        output.append(old + '\n')
                elif stripped != '# Managed by Winix Explorer file chooser integration.':
                    output.append(line)
            text = ''.join(output)
            if not text.strip() and entry['before'] is None:
                path.unlink(missing_ok=True)
            else:
                atomic(path, text)
        # A later external edit owns its values. Do not overwrite it on disable.
        del state['files'][str(path)]
        self.save_state(state)

    def configure(self, enabled, toolkits):
        state = self.read_state()
        allowed = {str(self.env_file), str(self.plasma_file), str(self.target), str(self.vm_launcher)}
        if state.get('target'):
            previous = Path(state['target'])
            if previous.parent != self.config / 'xdg-desktop-portal' or not re.fullmatch(r'(?:[a-z0-9_-]+-)?portals\.conf', previous.name):
                raise ValueError('Invalid saved portal configuration path.')
            allowed.add(str(previous))
        if any(path not in allowed for path in state['files']):
            raise ValueError('Invalid saved integration file path.')
        if state.get('enabled') and Path(state.get('target', '')) != self.target:
            if enabled:
                raise ValueError('Disable the existing desktop integration before changing desktop environments.')
        if not enabled:
            for name in list(state['files']):
                self.restore_file(state, Path(name), portal=name == state.get('target'))
            state.update(enabled=False, toolkits=False)
            self.save_state(state)
            return self.status()
        provider = Path(__file__).resolve().with_name('winixexplorer-filechooser')
        if not provider.is_file() or not os.access(provider, os.X_OK):
            raise ValueError('Install the Winix file chooser before enabling it.')
        launcher = None
        if toolkits:
            launcher = self.virt_manager_launcher()
            if launcher is not None:
                launcher = route_virt_manager_launcher(launcher, True)
            roots = [Path(p) for p in os.environ.get('QT_PLUGIN_PATH', '').split(':') if p]
            system_roots = list(Path('/usr/lib').glob('*/qt6/plugins'))
            private_root = provider.parent.parent / 'lib/winixexplorer/qt-portal-plugins'
            roots.append(private_root)
            qt_plugin_root = next((root for root in roots if (root / 'platformthemes/libqxdgdesktopportal.so').is_file()), None)
            if any((root / 'platformthemes/libqxdgdesktopportal.so').is_file() for root in system_roots):
                qt_plugin_root = None
            elif qt_plugin_root is None:
                raise ValueError('Install qt6-xdgdesktopportal-platformtheme to route Qt applications.')
            for path in (self.env_file, self.plasma_file):
                checked(path)
                if path.exists() and str(path) not in state['files']:
                    raise ValueError('A routing configuration already exists; preserve and review it first.')
        original = self.target.read_text() if checked(self.target).exists() else self.effective()
        previous_state = json.loads(json.dumps(state))
        paths = (self.target, self.env_file, self.plasma_file)
        if toolkits or str(self.vm_launcher) in state['files']:
            paths += (self.vm_launcher,)
        previous_files = {str(path): path.read_text() if checked(path).exists() else None for path in paths}
        state.update(enabled=True, target=str(self.target))
        try:
            self.own_file(state, self.target, set_preference(original, PROVIDER))
            if toolkits:
                env = '# Managed by Winix Explorer file chooser integration.\nGTK_USE_PORTAL=1\nQT_QPA_PLATFORMTHEME=xdgdesktopportal\n'
                shell = '# Managed by Winix Explorer file chooser integration.\nexport GTK_USE_PORTAL=1\nexport QT_QPA_PLATFORMTHEME=xdgdesktopportal\n'
                if qt_plugin_root is not None:
                    value = str(qt_plugin_root.resolve())
                    if any(character in value for character in '\n\r$"\\:'):
                        raise ValueError('Use the system Qt portal package with this installation path.')
                    env += 'QT_PLUGIN_PATH="' + value + '${QT_PLUGIN_PATH:+:${QT_PLUGIN_PATH}}"\n'
                    shell += 'export QT_PLUGIN_PATH=' + shlex.quote(value) + '${QT_PLUGIN_PATH:+:"$QT_PLUGIN_PATH"}\n'
                    state['qt_plugin_root'] = value
                else:
                    state.pop('qt_plugin_root', None)
                self.own_file(state, self.env_file, env)
                self.own_file(state, self.plasma_file, shell)
                if launcher is not None:
                    self.own_file(state, self.vm_launcher, launcher)
            else:
                for path in (self.env_file, self.plasma_file, self.vm_launcher):
                    if str(path) in state['files']:
                        self.restore_file(state, path)
            state['toolkits'] = toolkits
            if not toolkits:
                state.pop('qt_plugin_root', None)
            self.save_state(state)
        except Exception:
            # Preserve an already-enabled installation when changing its options
            # fails. Restore only the exact values published by this operation.
            for name, before in previous_files.items():
                path = checked(Path(name))
                current = path.read_text() if path.exists() else None
                if current == before:
                    continue
                applied = state['files'].get(name, {}).get('applied')
                restored = previous_state['files'].get(name, {}).get('before')
                if current == applied or (name not in state['files'] and current == restored):
                    if before is None:
                        path.unlink(missing_ok=True)
                    else:
                        atomic(path, before)
            self.save_state(previous_state)
            raise
        return self.status()


def main():
    desktop_environment()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('status', 'enable', 'disable'))
    parser.add_argument('--toolkits', action='store_true')
    args = parser.parse_args()
    try:
        if os.getuid() == 0:
            raise ValueError('Run this command as your desktop user.')
        integration = Integration()
        checked(integration.state_file)
        integration.state_dir.mkdir(parents=True, exist_ok=True, mode=0o700)
        lock = integration.state_dir / 'integration.lock'
        checked(lock)
        fd = os.open(lock, os.O_CREAT | os.O_RDWR | os.O_NOFOLLOW, 0o600)
        with os.fdopen(fd, 'w') as stream:
            fcntl.flock(stream, fcntl.LOCK_EX)
            result = integration.status() if args.action == 'status' else integration.configure(args.action == 'enable', args.toolkits)
        print(json.dumps(result))
    except (OSError, ValueError, configparser.Error, KeyError) as error:
        print(json.dumps({'ok': False, 'error': str(error)}))
        return 1
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
