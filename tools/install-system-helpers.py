#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Plan a hash-checked helper installation; apply only an explicit reviewed plan.

This never mounts volumes, changes settings, or removes older helper names.
Use --destdir for an unprivileged staging check.
"""
import argparse
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import stat
import tempfile

ROOT = Path(__file__).resolve().parent.parent
NAMES = ('winixexplorer-tcrypt', 'winixexplorer-network-mount')


def read_regular(path):
    fd = os.open(path, os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW)
    with os.fdopen(fd, 'rb') as f:
        if not stat.S_ISREG(os.fstat(f.fileno()).st_mode):
            raise ValueError('Not a regular file: ' + str(path))
        return f.read()


def sha(data):
    return hashlib.sha256(data).hexdigest()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    mode = p.add_mutually_exclusive_group(required=True)
    mode.add_argument('--plan', type=Path, help='Write a new reviewable installation manifest')
    mode.add_argument('--apply', type=Path, help='Apply a previously reviewed manifest')
    p.add_argument('--build-dir', type=Path, default=ROOT / 'work/build-this-pc')
    p.add_argument('--destdir', type=Path, help='Stage under this directory without root privileges')
    args = p.parse_args()
    if args.plan:
        sources = (args.build_dir.resolve() / NAMES[0], ROOT / 'this-pc/src/storage/networkmounthelper.py')
        payloads = [{'name': name, 'source': str(source), 'sha256': sha(read_regular(source))}
                    for name, source in zip(NAMES, sources)]
        with args.plan.open('x') as output:
            json.dump({'schema': 1, 'directory': '/usr/libexec', 'payloads': payloads}, output, indent=2)
            output.write(chr(10))
        print('Review source paths and SHA-256 values in ' + str(args.plan))
        return
    if args.destdir is None and os.geteuid() != 0:
        p.error('System installation requires administrator authentication; --destdir stages without it')
    manifest = json.loads(read_regular(args.apply))
    if manifest.get('schema') != 1 or manifest.get('directory') != '/usr/libexec':
        p.error('Unsupported installation manifest')
    payloads = manifest.get('payloads', [])
    if [entry.get('name') for entry in payloads] != list(NAMES):
        p.error('Manifest must contain exactly the two supported helpers')
    prepared = []
    for entry in payloads:
        source = Path(entry['source'])
        if not source.is_absolute():
            p.error('Manifest source paths must be absolute')
        data = read_regular(source)
        if sha(data) != entry['sha256']:
            p.error('Source changed since planning: ' + str(source))
        prepared.append((entry['name'], data))
    destination = (args.destdir.resolve() / 'usr/libexec') if args.destdir else Path('/usr/libexec')
    destination.mkdir(parents=True, exist_ok=True)
    for directory in [destination, *destination.parents]:
        info = directory.stat()
        if not args.destdir and (info.st_uid != 0 or info.st_mode & 0o022):
            p.error('System helper directory must be root-owned and not writable by others')
    for name, data in prepared:
        target = destination / name
        if target.is_symlink():
            p.error('Refusing a symbolic-link helper: ' + str(target))
        if target.exists():
            info = target.stat()
            if not stat.S_ISREG(info.st_mode) or (not args.destdir and (info.st_uid != 0 or info.st_mode & 0o022)):
                p.error('Refusing an unsafe existing helper: ' + str(target))
    # Validate every payload and target before replacing the first destination.
    for name, data in prepared:
        target = destination / name
        with tempfile.NamedTemporaryFile(dir=destination, prefix='.winix-helper-', delete=False) as output:
            temporary = Path(output.name)
            output.write(data)
            output.flush()
            os.fsync(output.fileno())
        try:
            temporary.chmod(0o755)
            if not args.destdir:
                os.chown(temporary, 0, 0)
            os.replace(temporary, target)
        finally:
            temporary.unlink(missing_ok=True)
        if read_regular(target) != data:
            raise RuntimeError('Installed helper verification failed')
    print(json.dumps({'installed': [str(destination / name) for name, data in prepared],
                      'timestamp_utc': datetime.now(timezone.utc).isoformat(), 'volumes_modified': False}, indent=2))


if __name__ == '__main__':
    main()
