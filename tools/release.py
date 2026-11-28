#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build and validate a release in disposable Debian filesystems, then save its bundle."""
import argparse
from datetime import datetime, timezone
import fcntl
import hashlib
import json
import os
import platform
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
from zoneinfo import ZoneInfo

from public_source import inventory
from release_checks import inspect_package, legacy_package_fixture, preserved, qt_results, runtime_baseline
from release_config import debian_version, ROOT, digest, identity, maintainer_parameters, policy, product_metadata, write_json
from release_environment import Capsule, extract_base, prepare_fake_tools, provision


def fingerprint(root):
    names = inventory(root)
    if any((root / name).is_symlink() for name in names):
        raise ValueError('Release source cannot contain symlinks')
    return {name: digest(root / name) for name in names}


CACHE_RECIPES = ('tools/release_environment.py', 'tools/debian-build-dependencies.txt',
                 'tools/bootstrap-rust.py', 'tools/rust-toolchain.json')


def seed_build_cache(parent, work, inputs, base_sha256):
    """Clone compatible local build material; never import approval or runtime state."""
    parent, work = Path(parent).resolve(), Path(work).resolve()
    if parent == work or parent.is_relative_to(work) or work.is_relative_to(parent):
        raise ValueError('Build cache and new run must be separate directories')
    state = json.loads((parent / 'state.json').read_text())
    if (state['steps'].get('build', {}).get('status') != 'passed'
            or state['steps'].get('base', {}).get('result', {}).get('sha256') != base_sha256
            or any(state['inputs'].get(name) != inputs.get(name) or name not in inputs for name in CACHE_RECIPES)):
        raise ValueError('Build cache recipes or verified base are incompatible')
    marker = parent / 'build-rootfs/.winix-release-environment.json'
    if json.loads(marker.read_text()).get('base_sha256') != base_sha256:
        raise ValueError('Build cache environment marker disagrees with its base')
    names = ('build-rootfs', 'build', 'host')
    if any(not (parent / name).is_dir() or (parent / name).is_symlink() or (work / name).exists() for name in names):
        raise ValueError('Build cache requires real source directories and new destinations')
    copied = []
    try:
        for name in names:
            copied.append(work / name)
            def ignore_scratch(directory, entries):
                return {entry for entry in entries if Path(directory) == parent / 'build'
                        and entry.startswith(('runtime-', 'stage-', 'deps-'))}
            shutil.copytree(parent / name, work / name, symlinks=True,
                            ignore=ignore_scratch if name == 'build' else None)
        result = {'parent_release': state['identity'], 'base_sha256': base_sha256,
                  'recipes': {name: inputs[name] for name in CACHE_RECIPES},
                  'cloned_directories': list(names), 'test_or_approval_results_reused': False}
        write_json(work / 'build-cache.json', result)
        return result
    except BaseException:
        for path in reversed(copied):
            if path.is_dir():
                shutil.rmtree(path)
        raise


def host_run(command, log, *, env=None, timeout=3600):
    log.parent.mkdir(parents=True, exist_ok=True)
    with log.open('w') as stream:
        subprocess.run(list(map(str, command)), env=env, stdout=stream, stderr=subprocess.STDOUT,
                       check=True, timeout=timeout)


def verify_base_request(data, requested_sha256):
    previous = data['steps'].get('base', {})
    actual = (previous.get('result') or {}).get('sha256')
    if requested_sha256 and previous.get('status') == 'passed' and actual != requested_sha256:
        raise ValueError('Base filesystem changed; start a new run')


class Journal:
    """Checkpoint only successful checks against unchanged inputs and output digests."""
    def __init__(self, work, inputs, release, profile, resume, refresh=False):
        self.work, self.path = work, work / 'state.json'
        if self.path.exists():
            if not resume:
                raise ValueError('Work directory already has a run; use --resume or a new directory')
            self.data = json.loads(self.path.read_text())
            if self.data['identity'] != release or self.data['profile'] != profile:
                raise ValueError('Source, release identity or profile changed; start a new run')
            if refresh:
                if self.data.get('output') or self.data.get('pending_output'):
                    raise ValueError('A completed/pending output cannot be refreshed; start a new run')
                history = work / 'history' / datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%S%f')
                history.mkdir(parents=True)
                for name in ('state.json', 'report.json', 'archive.json'):
                    if (work / name).is_file():
                        shutil.copy2(work / name, history / name)
                for name in ('logs', 'checks'):
                    if (work / name).is_dir():
                        shutil.copytree(work / name, history / name, symlinks=True)
                environment_keys = ('tools/release_environment.py', 'tools/debian-build-dependencies.txt')
                compatible = all(key in inputs and self.data['inputs'].get(key) == inputs[key] for key in environment_keys)
                old_policy = work / 'source/tools/release-policy.json'
                if old_policy.is_file():
                    previous_policy = json.loads(old_policy.read_text())
                    current_policy = policy()
                    compatible &= all(previous_policy.get(key) == current_policy.get(key)
                                      for key in ('distribution', 'architecture', 'suite', 'mirror'))
                else:
                    compatible = False
                keep = {'base'}
                if compatible:
                    keep.add('build-environment')
                if self.data.get('build_cache_from'):
                    if (compatible and self.data['steps'].get('build-cache', {}).get('status') == 'passed'
                            and all(key in inputs and self.data['inputs'].get(key) == inputs[key] for key in CACHE_RECIPES)):
                        keep.add('build-cache')
                    else:
                        self.data.pop('build_cache_from', None)
                        (work / 'build-cache.json').unlink(missing_ok=True)
                if all(key in inputs and self.data['inputs'].get(key) == inputs[key]
                       for key in ('tools/bootstrap-rust.py', 'tools/rust-toolchain.json')):
                    keep.add('rust')
                self.data['steps'] = {name: row for name, row in self.data['steps'].items() if name in keep}
                self.data['inputs'] = inputs
                self.data.pop('status', None)
                self.data['refreshed_utc'] = datetime.now(timezone.utc).isoformat()
                self.save()
            elif self.data['inputs'] != inputs:
                raise ValueError('Source changed; start a new run or explicitly use --resume --refresh-source')
        else:
            if resume:
                raise ValueError('There is no run to resume')
            self.data = {'schema': 1, 'inputs': inputs, 'identity': release, 'profile': profile,
                         'created_utc': datetime.now(timezone.utc).isoformat(), 'steps': {}}
            self.save()

    def save(self):
        write_json(self.path, self.data)
        checks = {name: {key: value for key, value in row.items()
                        if key in ('status', 'result', 'reason', 'error', 'started_utc', 'finished_utc')}
                  for name, row in self.data['steps'].items()}
        status = self.data.get('status', 'running')
        if any(row['status'] in ('failed', 'interrupted') for row in checks.values()):
            status = 'failed'
        write_json(self.work / 'report.json', {'schema': 1, 'release': self.data['identity'],
                   'profile': self.data['profile'], 'status': status, 'checks': checks,
                   'ready_for_release': status == 'passed' and self.data['profile'] == 'desktop'})

    def verify_outputs(self, row):
        for name, expected in row.get('outputs', {}).items():
            path = self.work / name
            if not path.is_file() or path.is_symlink() or digest(path) != expected:
                raise ValueError('Checkpoint output changed: ' + name)

    def run(self, name, action, *, outputs=(), cache=True):
        previous = self.data['steps'].get(name, {})
        if cache and previous.get('status') == 'passed':
            self.verify_outputs(previous)
            print(name + ': cached', flush=True)
            return previous.get('result')
        print(name + ': running', flush=True)
        row = {'status': 'running', 'started_utc': datetime.now(timezone.utc).isoformat()}
        self.data['steps'][name] = row
        self.save()
        try:
            result = action()
            row.update(status='passed', result=result,
                       outputs={str(Path(p).relative_to(self.work)): digest(p) for p in outputs})
            print(name + ': passed', flush=True)
            return result
        except BaseException as error:
            row.update(status='interrupted' if isinstance(error, KeyboardInterrupt) else 'failed', error=str(error))
            print(name + ': ' + row['status'] + '; see logs in ' + str(self.work / 'logs'), flush=True)
            raise
        finally:
            row['finished_utc'] = datetime.now(timezone.utc).isoformat()
            self.save()

    def skipped(self, name, reason):
        self.data['steps'][name] = {'status': 'skipped', 'reason': reason}
        self.save()


def require_steps(steps, names):
    missing = [name for name in names if steps.get(name, {}).get('status') != 'passed']
    if missing:
        raise ValueError('Release gate has incomplete required checks: ' + ', '.join(missing))


def publish_bundle(candidate, output):
    if output.exists() or output.is_symlink():
        raise ValueError('Refusing to replace an existing output bundle: ' + str(output))
    output.parent.mkdir(parents=True, exist_ok=True)
    temporary = Path(tempfile.mkdtemp(prefix='.winix-release-', dir=output.parent))
    try:
        for source in candidate.iterdir():
            if not source.is_file() or source.is_symlink():
                raise ValueError('Unexpected candidate bundle entry')
            shutil.copy2(source, temporary / source.name)
            if digest(source) != digest(temporary / source.name):
                raise ValueError('Bundle copy checksum mismatch')
        if output.exists() or output.is_symlink():
            raise ValueError('Output appeared concurrently')
        temporary.rename(output)
    finally:
        if temporary.exists():
            shutil.rmtree(temporary)


def verify_bundle(output, expected):
    if not output.is_dir() or output.is_symlink():
        raise ValueError('Completed output bundle is missing or is a symlink')
    actual = {p.name for p in output.iterdir()}
    if actual != set(expected):
        raise ValueError('Completed output bundle file list changed')
    for name, value in expected.items():
        if Path(name).name != name or (output / name).is_symlink() or digest(output / name) != value:
            raise ValueError('Completed output bundle changed: ' + name)


def cached_base(cache):
    marker = cache / 'base.json'
    if not marker.is_file() or marker.is_symlink():
        return None
    value = json.loads(marker.read_text())
    name = value.get('file', '')
    if not re.fullmatch(r'[0-9a-f]{64}[.]tar', name):
        raise ValueError('Invalid cached base identity')
    path = cache / name
    if path.is_symlink() or digest(path) != value['sha256']:
        raise ValueError('Cached base filesystem checksum mismatch')
    return path, value['sha256']


def remember_base(archive, expected, cache):
    if archive.is_symlink() or digest(archive) != expected:
        raise ValueError('Base filesystem checksum mismatch')
    cache.mkdir(parents=True, exist_ok=True)
    target = cache / (expected + '.tar')
    if not target.exists():
        with tempfile.NamedTemporaryFile(prefix='base-', dir=cache, delete=False) as stream:
            temporary = Path(stream.name)
        try:
            shutil.copyfile(archive, temporary)
            if digest(temporary) != expected:
                raise ValueError('Base filesystem changed while copying')
            try:
                os.link(temporary, target)
            except FileExistsError:
                if target.is_symlink() or digest(target) != expected:
                    raise ValueError('Concurrent base cache checksum mismatch')
        finally:
            temporary.unlink(missing_ok=True)
    if target.is_symlink() or digest(target) != expected:
        raise ValueError('Cached base checksum mismatch')
    write_json(cache / 'base.json', {'file': target.name, 'sha256': expected})
    return target, expected


def remove_owned(path, work):
    if not path.parent.resolve().is_relative_to(work) or path == work:
        raise ValueError('Refusing cleanup outside the release work directory')
    if path.is_symlink():
        path.unlink()
    elif path.exists():
        shutil.rmtree(path)


def synchronize_host(fresh, destination):
    """Retain mtimes only for byte-identical reconstructed files, preserving CMake's cache."""
    names = {p.relative_to(fresh) for p in fresh.rglob('*')}
    destination.mkdir(parents=True, exist_ok=True)
    for relative in sorted(names, key=lambda p: len(p.parts)):
        source, target = fresh / relative, destination / relative
        if source.is_symlink():
            if not target.is_symlink() or target.readlink() != source.readlink():
                if target.exists() or target.is_symlink():
                    if target.is_dir() and not target.is_symlink():
                        shutil.rmtree(target)
                    else:
                        target.unlink()
                target.symlink_to(source.readlink())
        elif source.is_dir():
            if target.is_symlink() or (target.exists() and not target.is_dir()):
                target.unlink()
            target.mkdir(exist_ok=True)
        elif target.is_symlink() or not target.is_file() or digest(source) != digest(target):
            if target.is_symlink():
                target.unlink()
            elif target.is_dir():
                shutil.rmtree(target)
            shutil.copy2(source, target)
    for target in sorted(destination.rglob('*'), key=lambda p: len(p.parts), reverse=True):
        if target.relative_to(destination) not in names:
            if target.is_dir() and not target.is_symlink():
                target.rmdir()
            else:
                target.unlink()


def preflight(args, cache):
    if os.geteuid() == 0:
        raise ValueError('Run releases as a normal user; installation is isolated automatically')
    host = dict(line.split('=', 1) for line in Path('/etc/os-release').read_text().splitlines() if '=' in line)
    if host.get('ID', '').strip('"') != 'debian' or host.get('VERSION_ID', '').strip('"') != '13' or platform.machine() != 'x86_64':
        raise ValueError('This release workflow targets Debian 13 amd64 hosts')
    missing = [name for name in ('bwrap', 'fakeroot', 'faked-sysv', 'dpkg-deb', 'readelf', 'git') if not shutil.which(name)]
    if missing:
        raise ValueError('Missing host prerequisites: ' + ', '.join(missing))
    if args.base_rootfs and not args.base_sha256:
        raise ValueError('--base-rootfs requires its independently verified --base-sha256')
    if args.base_sha256 and not args.base_rootfs:
        raise ValueError('--base-sha256 requires --base-rootfs')
    if args.base_sha256 and not re.fullmatch('[0-9a-f]{64}', args.base_sha256):
        raise ValueError('Invalid base SHA-256')
    if not args.base_rootfs and cached_base(cache) is None:
        missing = [name for name in ('mmdebstrap', 'newuidmap', 'newgidmap') if not shutil.which(name)]
        if missing:
            raise ValueError('First setup needs mmdebstrap and uidmap, or --base-rootfs with --base-sha256')
    if args.profile == 'desktop':
        runtime = Path(os.environ.get('XDG_RUNTIME_DIR', '/nonexistent'))
        if not (runtime / os.environ.get('WAYLAND_DISPLAY', '/nonexistent')).is_socket():
            raise ValueError('Desktop profile requires a Wayland user session; --profile ci records session checks as skipped')
        if not (runtime / 'systemd/private').is_socket():
            raise ValueError('Desktop profile requires the real systemd user manager')


def execute(args, work, output):
    release, settings = identity(), policy()
    inputs = fingerprint(ROOT)
    journal = Journal(work, inputs, release, args.profile, args.resume, args.refresh_source)
    verify_base_request(journal.data, args.base_sha256)
    parameters = maintainer_parameters(journal.data.get('build_parameters', {}))
    if journal.data.get('build_parameters', parameters) != parameters:
        raise ValueError('Maintainer metadata changed; start a new run')
    journal.data['build_parameters'] = parameters
    if journal.data.get('requested_output', str(output)) != str(output):
        raise ValueError('A resumed run must keep its requested output directory')
    journal.data['requested_output'] = str(output)
    cache_from = str(args.build_cache_from.resolve()) if args.build_cache_from else journal.data.get('build_cache_from')
    if journal.data.get('build_cache_from', cache_from) != cache_from:
        raise ValueError('A resumed run must keep its build cache origin')
    if cache_from:
        journal.data['build_cache_from'] = cache_from
    journal.save()
    source, candidate, logs = work / 'source', work / 'candidate', work / 'logs'
    candidate.mkdir(exist_ok=True)
    package_name = product_metadata()['package']
    package = candidate / f'{package_name}_{debian_version(release)}_amd64.deb'
    source_archive = candidate / f'winix-explorer-{release["version"]}-source.tar.xz'
    cache = ROOT / 'work/release-cache'
    pending = journal.data.get('pending_output')
    completed = journal.data.get('output')
    if args.resume and (completed or (pending and output.exists())):
        previous_output = Path(completed or pending['path'])
        if previous_output != output:
            raise ValueError('A resumed completed run must keep its output directory')
        sums = journal.data.get('output_files', pending['files'] if pending else {})
        verify_bundle(output, sums)
        journal.data.update(output=str(output), output_files=sums, status='passed')
        journal.data.pop('pending_output', None)
        journal.save()
        print('Completed bundle verified: ' + str(output), flush=True)
        return

    def freeze():
        remove_owned(source, work)
        source_archive.unlink(missing_ok=True)
        host_run([sys.executable, '-B', ROOT / 'tools/prepare-public-source.py', '--output', source,
                  '--archive', source_archive], logs / 'source.log')
        manifest = json.loads((source / '.public-source-manifest.json').read_text())
        if manifest != inputs:
            raise ValueError('Source changed while freezing the release')
        return {'files': len(manifest), 'manifest_sha256': digest(source / '.public-source-manifest.json')}

    journal.run('source', freeze, outputs=(source / '.public-source-manifest.json', source_archive))
    for name, expected in inputs.items():
        if digest(source / name) != expected:
            raise ValueError('Frozen source changed: ' + name)
    prepare_fake_tools(work / 'fake-tools')

    def base():
        if args.base_rootfs:
            path, expected = remember_base(args.base_rootfs.resolve(), args.base_sha256, cache)
        else:
            previous = cached_base(cache)
            if previous:
                path, expected = previous
            else:
                temporary = work / 'base.tar.xz'
                temporary.unlink(missing_ok=True)
                host_run(['mmdebstrap', '--mode=unshare', '--variant=minbase', '--format=tar', '--skip=output/dev',
                          '--architectures=amd64', '--include=ca-certificates', settings['suite'],
                          temporary, settings['mirror']], logs / 'base.log')
                path, expected = remember_base(temporary, digest(temporary), cache)
        write_json(work / 'base.json', {'file': str(path), 'sha256': expected})
        return {'sha256': expected}

    journal.run('base', base, outputs=(work / 'base.json',))
    base_info = json.loads((work / 'base.json').read_text())
    build_root, runtime_root = work / 'build-rootfs', work / 'runtime-rootfs'
    if cache_from:
        journal.run('build-cache', lambda: seed_build_cache(cache_from, work, inputs, base_info['sha256']),
                    outputs=(work / 'build-cache.json',))

    def environment(root, packages, name):
        seeded = json.loads((work / 'build-cache.json').read_text()) if (work / 'build-cache.json').is_file() else {}
        reuse = (name == 'build-environment' and root.is_dir()
                 and seeded.get('base_sha256') == base_info['sha256']
                 and all(seeded.get('recipes', {}).get(key) == inputs.get(key) for key in CACHE_RECIPES))
        if not reuse:
            remove_owned(root, work)
            extract_base(Path(base_info['file']), base_info['sha256'], root)
        if name == 'runtime-environment':
            (work / 'runtime-baseline.json').unlink(missing_ok=True)
        provision(Capsule(root, source, work), packages, logs / name)
        return {'packages': packages, 'base_sha256': base_info['sha256']}

    packages = [line.strip() for line in (source / 'tools/debian-build-dependencies.txt').read_text().splitlines()
                if line.strip() and not line.lstrip().startswith('#')]
    journal.run('build-environment', lambda: environment(build_root, packages, 'build-environment'),
                outputs=(build_root / '.winix-release-environment.json',))
    journal.run('runtime-environment', lambda: environment(runtime_root,
                settings['runtime_test_packages'] + ['dolphin-data'], 'runtime-environment'),
                outputs=(runtime_root / '.winix-release-environment.json',))
    build, runtime = Capsule(build_root, source, work), Capsule(runtime_root, source, work)

    # Shared downloads remain checksum-pinned; optional local build material was cloned above.
    for folder, manifest in (('debian', json.loads((source / 'tools/source-inputs.json').read_text())),
                             ('rust', json.loads((source / 'tools/rust-toolchain.json').read_text()))):
        destination = work / 'cache' / folder
        destination.mkdir(parents=True, exist_ok=True)
        old = ROOT / 'work/downloads' / ('rust' if folder == 'rust' else '')
        for item in manifest['files']:
            path = old / item['name']
            if path.is_file() and not path.is_symlink() and not (destination / path.name).exists() and digest(path) == item['sha256']:
                shutil.copy2(path, destination / path.name)

    def reconstruct():
        remove_owned(work / 'host-new', work)
        build.run(['python3', '-B', '/source/tools/reconstruct-host.py', '--download',
                   '--inputs-dir', '/work/cache/debian', '--output', '/work/host-new'], logs / 'reconstruct.log')
        synchronize_host(work / 'host-new', work / 'host')
        remove_owned(work / 'host-new', work)
        write_json(work / 'host-input.json', {'cmake_sha256': digest(work / 'host/CMakeLists.txt')})
        return {'verified_pinned_inputs': True}

    journal.run('reconstruct', reconstruct, outputs=(work / 'host-input.json',))
    journal.run('rust', lambda: build.run(['python3', '-B', '/source/tools/bootstrap-rust.py', '--prefix',
                '/work/toolchain', '--cache', '/work/cache/rust'], logs / 'rust.log'),
                outputs=(work / 'toolchain/bin/rustc', work / 'toolchain/bin/cargo'))
    journal.run('tool-tests', lambda: build.run(['python3', '-B', '-m', 'unittest', 'discover', '-s',
                '/source/tests', '-v'], logs / 'tool-tests.log'), outputs=(logs / 'tool-tests.log',))

    def compile_package():
        for path in (package, package.with_name(package.name + '.json'), candidate / 'SHA256SUMS'):
            path.unlink(missing_ok=True)
        build.run(['env', *(key + '=' + value for key, value in parameters.items()),
                   'python3', '-B', '/source/tools/build-debian-package.py', '--testing', '--jobs', str(args.jobs),
                   '--source-dir', '/work/host', '--work-dir', '/work/build', '--output-dir', '/work/candidate',
                   '--version', release['version']], logs / 'build.log')
        return {'sha256': digest(package), 'jobs': args.jobs, 'cargo_jobs': 2, 'maintainer': parameters}

    journal.run('build', compile_package, outputs=(package, package.with_name(package.name + '.json')))

    def inspect():
        for name in ('extracted', 'control'):
            remove_owned(work / name, work)
        result = inspect_package(package, work / 'extracted', work / 'control', release)
        write_json(work / 'archive.json', result)
        return result

    journal.run('archive', inspect, outputs=(work / 'archive.json',))
    journal.run('matrix', lambda: build.run(['python3', '-B', '/source/tools/release-checks.py', 'matrix',
                '--build-root', '/work/build', '--extracted', '/work/extracted', '--stage', '/work/stage',
                '--output', '/work/checks/matrix'], logs / 'matrix.log'), outputs=(work / 'checks/matrix/results.json',))

    baseline_file = work / 'runtime-baseline.json'
    if not baseline_file.exists():
        write_json(baseline_file, runtime_baseline(runtime_root))
    baseline = json.loads(baseline_file.read_text())
    installed_files = list(json.loads(package.with_name(package.name + '.json').read_text())['runtime_files_sha256'])
    installed_files += [str(p.relative_to(work / 'extracted')) for p in (work / 'extracted/usr').rglob('*') if p.is_symlink()]
    try:
        journal.run('install', lambda: runtime.run(['apt-get', 'install', '-y', '--no-install-recommends', '--reinstall',
                    '/work/candidate/' + package.name], logs / 'install.log', root_user=True), cache=False)
        preserved(runtime_root, baseline)
        journal.run('installed-startup', lambda: runtime.run(['python3', '-B', '/source/tools/check-debian-install.py',
                    '--output', '/work/checks/installed/results.json'], logs / 'installed.log'),
                    outputs=(work / 'checks/installed/results.json',))

        def chooser():
            runtime.run(['python3', '-B', '/source/changes/additions/src/filechooser/tests/run-tests.py',
                         '--build-dir', '/work/build/build-host', '--output-dir', '/work/checks/chooser',
                         '--provider', '/usr/libexec/winixexplorer-filechooser', '--winix-plugin-dir',
                         '/usr/lib/winixexplorer/plugins', '--qt-plugin-dir', '/usr/lib/x86_64-linux-gnu/qt6/plugins'],
                        logs / 'chooser.log')
            result = {name: qt_results(work / f'checks/chooser/{name}.log') for name in ('unit', 'settings', 'native')}
            write_json(work / 'checks/chooser/results.json', result)
            return result

        journal.run('installed-chooser', chooser, outputs=(work / 'checks/chooser/results.json',))
        if args.profile == 'desktop':
            journal.run('wayland-startup', lambda: runtime.run(['dbus-run-session', '--config-file',
                        '/source/changes/additions/src/filechooser/tests/session.conf', '--', 'python3', '-B',
                        '/source/tools/release-checks.py', 'wayland', '--output', '/work/checks/wayland.json'],
                        logs / 'wayland.log', wayland=True), outputs=(work / 'checks/wayland.json',))

            def preview():
                with tempfile.TemporaryDirectory(prefix='winix-release-preview-') as temporary:
                    env = {k: v for k, v in os.environ.items() if not k.startswith(('WINIX', 'EXPECT_', 'INLINE_CREATION'))
                           and k not in ('LD_PRELOAD', 'QT_PLUGIN_PATH', 'QT_QPA_PLATFORMTHEME')}
                    env.update(HOME=temporary, PATH='/usr/local/bin:/usr/bin:/bin',
                               LD_LIBRARY_PATH=str(work / 'extracted/usr/lib/winixexplorer'), QT_QPA_PLATFORM='offscreen')
                    for name in ('config', 'data', 'cache', 'state'):
                        (Path(temporary) / name).mkdir()
                        env['XDG_' + name.upper() + '_HOME'] = str(Path(temporary) / name)
                    host_run([sys.executable, '-B', source / 'winixpreview/tests/integration.py',
                              work / 'extracted/usr/bin/winixpreview-inspect', '-v'], logs / 'preview.log', env=env)
                text = (logs / 'preview.log').read_text()
                match = re.search(r'Ran (\d+) tests?', text)
                if not match or int(match[1]) == 0 or not text.rstrip().endswith('OK'):
                    raise ValueError('Preview integration produced no tests or skipped required cases')
                result = {'passed': int(match[1]), 'failed': 0, 'skipped': 0}
                write_json(work / 'checks/preview.json', result)
                return result

            journal.run('preview-sandbox', preview, outputs=(work / 'checks/preview.json',))
        else:
            for name in ('wayland-startup', 'preview-sandbox'):
                journal.skipped(name, 'CI profile has no native Wayland/systemd session; not certified for release')
        journal.run('reinstall', lambda: runtime.run(['apt-get', 'install', '-y', '--no-install-recommends', '--reinstall',
                    '/work/candidate/' + package.name], logs / 'reinstall.log', root_user=True), cache=False)
        preserved(runtime_root, baseline)
        journal.run('remove', lambda: runtime.run(['apt-get', 'remove', '-y', package_name],
                    logs / 'remove.log', root_user=True), cache=False)
        preserved(runtime_root, baseline, removed=True, file_names=installed_files,
                  retained_conffiles=('/etc/apparmor.d/winix-preview-bwrap',))

        def rename_upgrade():
            legacy = legacy_package_fixture(work / 'rename-fixture/winixexplorer_0.1.0_all.deb')
            runtime.run(['apt-get', 'install', '-y', '--no-install-recommends', '/work/rename-fixture/' + legacy.name],
                        logs / 'legacy-install.log', root_user=True)
            runtime.run(['apt-get', 'install', '-y', '--no-install-recommends', '/work/candidate/' + package.name],
                        logs / 'rename-upgrade.log', root_user=True)
            query = subprocess.run(['dpkg-query', '--admindir=' + str(runtime_root / 'var/lib/dpkg'),
                                    '-W', '-f=${db:Status-Status}', 'winixexplorer'], capture_output=True, text=True)
            if query.stdout.strip() in ('installed', 'unpacked', 'half-configured', 'half-installed'):
                raise ValueError('Legacy package was not removed by the rename transition')
            if (runtime_root / 'usr/share/doc/winixexplorer/legacy-rename-fixture').exists():
                raise ValueError('Legacy-only package file survived the rename transition')
            receipt = json.loads(package.with_name(package.name + '.json').read_text())
            if any(digest(runtime_root / name) != value for name, value in receipt['runtime_files_sha256'].items()):
                raise ValueError('Rename transition did not install the complete verified payload')
            runtime.run(['env', 'QT_QPA_PLATFORM=offscreen', '/usr/bin/winix-explorer', '--version'],
                        logs / 'rename-command.log')
            if 'winixexplorer ' + release['version'] not in (logs / 'rename-command.log').read_text().splitlines():
                raise ValueError('Public command failed after package replacement')
            result = {'legacy_package': 'winixexplorer', 'package': package_name, 'legacy_removed': True,
                      'shared_files_replaced': True, 'complete_payload_verified': True, 'public_command_verified': True,
                      **preserved(runtime_root, baseline)}
            write_json(work / 'checks/rename-upgrade.json', result)
            return result

        journal.run('rename-upgrade', rename_upgrade, cache=False, outputs=(work / 'checks/rename-upgrade.json',))
        journal.run('purge', lambda: runtime.run(['apt-get', 'purge', '-y', package_name],
                    logs / 'purge.log', root_user=True), cache=False)
        preservation = preserved(runtime_root, baseline, removed=True, file_names=installed_files)
    except BaseException:
        # Keep test failure as the primary result and retain the filesystem/logs for diagnosis.
        try:
            runtime.run(['apt-get', 'purge', '-y', package_name], logs / 'cleanup-after-failure.log', root_user=True)
        except (OSError, subprocess.SubprocessError):
            pass
        raise

    required = ['source', 'base', 'build-environment', 'runtime-environment', 'reconstruct', 'rust', 'tool-tests',
                'build', 'archive', 'matrix', 'install', 'installed-startup', 'installed-chooser', 'reinstall', 'remove', 'rename-upgrade', 'purge']
    if args.profile == 'desktop':
        required += settings['desktop_checks']
    require_steps(journal.data['steps'], required)
    if fingerprint(ROOT) != inputs or any(digest(source / n) != value for n, value in inputs.items()):
        raise ValueError('Source changed during validation; no output bundle approved')
    cargo = work / 'build/build-winixpreview/calamine/Cargo.lock'
    shutil.copy2(cargo, candidate / 'office.Cargo.lock')
    write_json(candidate / 'source-inputs.json', inputs)
    checks = {name: {key: value for key, value in row.items() if key in ('status', 'result', 'reason')}
              for name, row in journal.data['steps'].items()}
    versions = {name: dict(line.split(' ', 1) for line in (logs / name / 'versions.log').read_text().splitlines())
                for name in ('build-environment', 'runtime-environment')}
    write_json(candidate / 'environment-versions.json', versions)
    report = {'schema': 1, 'release': release, 'profile': args.profile, 'ready_for_release': args.profile == 'desktop',
              'package_sha256': digest(package), 'source_sha256': digest(source_archive), 'checks': checks,
              'matrix': json.loads((work / 'checks/matrix/results.json').read_text()), 'preservation': preservation,
              'optional_checks_not_run': settings['documented_optional_checks'],
              'completed_utc': datetime.now(timezone.utc).isoformat(),
              'completed_local': datetime.now(ZoneInfo('Africa/Tunis')).strftime('%Y-%m-%d %H:%M:%S'),
              'timezone': 'Africa/Tunis', 'uploaded': False, 'installed_on_host': False}
    write_json(candidate / 'release-report.json', report)
    files = {p.name: digest(p) for p in candidate.iterdir() if p.is_file()
             and p.name not in ('SHA256SUMS', 'release-manifest.json')}
    write_json(candidate / 'release-manifest.json', {'schema': 1, 'release': release, 'profile': args.profile,
               'ready_for_release': report['ready_for_release'], 'files': files})
    (candidate / 'SHA256SUMS').write_text(''.join(digest(p) + '  ' + p.name + '\n' for p in sorted(candidate.iterdir())
                                               if p.is_file() and p.name != 'SHA256SUMS'))
    output_files = {p.name: digest(p) for p in candidate.iterdir()}
    journal.data['pending_output'] = {'path': str(output), 'files': output_files}
    journal.save()
    publish_bundle(candidate, output)
    journal.data['output'] = str(output)
    journal.data['output_files'] = output_files
    journal.data.pop('pending_output', None)
    journal.data['status'] = 'passed'
    journal.save()
    print('Verified ' + args.profile + ' bundle: ' + str(output), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--profile', choices=('desktop', 'ci'))
    parser.add_argument('--version', help='Assert the current AppStream version')
    parser.add_argument('--work-dir', type=Path)
    parser.add_argument('--output-dir', type=Path)
    parser.add_argument('--build-cache-from', type=Path, help='Clone a compatible completed build run into a new run; rerun every required check')
    parser.add_argument('--base-rootfs', type=Path)
    parser.add_argument('--base-sha256')
    parser.add_argument('--jobs', type=int, default=3)
    parser.add_argument('--resume', action='store_true')
    parser.add_argument('--refresh-source', action='store_true', help='With --resume, invalidate source/check results and rebuild incrementally; runtime filesystem is recreated')
    parser.add_argument('--plan', action='store_true', help='Show identity, test policy and prerequisites without running anything')
    args = parser.parse_args()
    try:
        previous = {}
        if args.resume and args.work_dir and (args.work_dir / 'state.json').is_file():
            previous = json.loads((args.work_dir / 'state.json').read_text())
        args.profile = args.profile or previous.get('profile', 'desktop')
        release = identity()
        if args.version and args.version != release['version']:
            raise ValueError('--version disagrees with AppStream; edit its first release entry for a new version')
        if args.jobs < 1:
            raise ValueError('--jobs must be positive')
        if args.plan:
            print(json.dumps({'identity': release, 'policy': policy(), 'profile': args.profile,
                              'host_prerequisites': ['Debian 13 amd64', 'python3', 'bubblewrap', 'fakeroot', 'binutils'],
                              'first_setup': 'mmdebstrap + uidmap, or a verified --base-rootfs archive',
                              'desktop_session_required': args.profile == 'desktop'}, indent=2))
            return 0
        if args.resume and not args.work_dir:
            raise ValueError('--resume requires --work-dir')
        if args.refresh_source and not args.resume:
            raise ValueError('--refresh-source requires --resume')
        preflight(args, ROOT / 'work/release-cache')
        stamp = datetime.now(ZoneInfo('Africa/Tunis')).strftime('%Y%m%d-%H%M%S')
        work = (args.work_dir or ROOT / f'work/release-runs/{release["version"]}-{stamp}').absolute()
        output = (args.output_dir or (Path(previous['requested_output']) if previous.get('requested_output') else
                  ROOT / ('work/releases' if args.profile == 'desktop' else 'work/candidates') / release['version'])).absolute()
        if work.is_symlink() or work.resolve() == ROOT or output.is_relative_to(work) or work.is_relative_to(output):
            raise ValueError('Work/output directories must be separate and cannot replace the source tree')
        if work.exists() and not args.resume:
            raise ValueError('Choose a new work directory, or use --resume')
        if output.exists() and not args.resume:
            raise ValueError('Refusing an existing output bundle')
        work.mkdir(parents=True, exist_ok=True)
        output.parent.mkdir(parents=True, exist_ok=True)
        with (work / '.lock').open('a') as lock, (output.parent / ('.' + output.name + '.lock')).open('a') as output_lock:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            fcntl.flock(output_lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            print('Work directory: ' + str(work), flush=True)
            print('Target bundle: ' + str(output), flush=True)
            execute(args, work.resolve(), output)
        return 0
    except (ValueError, RuntimeError, OSError, subprocess.SubprocessError) as error:
        print('Release stopped: ' + str(error), file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print('Release interrupted; use the same --work-dir with --resume.', file=sys.stderr)
        return 130


if __name__ == '__main__':
    raise SystemExit(main())
