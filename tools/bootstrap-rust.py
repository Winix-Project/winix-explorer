#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Install pinned official Rust components under a user-selected local prefix."""
import argparse
import hashlib
import json
from pathlib import Path
import platform
import shutil
import subprocess
import tarfile
import tempfile
import urllib.request

ROOT = Path(__file__).resolve().parent.parent

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--prefix', type=Path, default=ROOT / 'work/toolchains/rust')
    p.add_argument('--cache', type=Path, default=ROOT / 'work/downloads/rust')
    args = p.parse_args()
    manifest = json.loads((ROOT / 'tools/rust-toolchain.json').read_text())
    if platform.system() != 'Linux' or platform.machine() != 'x86_64':
        p.error('The pinned bootstrap targets Linux x86_64; install a compatible Rust toolchain for other targets')
    prefix, cache = args.prefix.resolve(), args.cache.resolve()
    cache.mkdir(parents=True, exist_ok=True)
    for entry in manifest['files']:
        archive = cache / entry['name']
        if archive.is_symlink(): p.error('Refusing symbolic-link toolchain input')
        if not archive.exists():
            temporary = None
            try:
                with urllib.request.urlopen(entry['url'], timeout=90) as response, tempfile.NamedTemporaryFile(dir=cache, delete=False) as output:
                    temporary = Path(output.name)
                    if not response.url.startswith('https://'): raise RuntimeError('Rust download left HTTPS')
                    shutil.copyfileobj(response, output)
                if hashlib.sha256(temporary.read_bytes()).hexdigest() != entry['sha256']:
                    raise RuntimeError('Rust component checksum mismatch')
                temporary.rename(archive)
            finally:
                if temporary is not None: temporary.unlink(missing_ok=True)
        if hashlib.sha256(archive.read_bytes()).hexdigest() != entry['sha256']:
            p.error('Toolchain checksum mismatch: ' + str(archive))
        with tempfile.TemporaryDirectory(prefix='winix-rust-') as scratch:
            with tarfile.open(archive) as source: source.extractall(scratch, filter='data')
            installer = Path(scratch) / entry['name'].removesuffix('.tar.xz') / 'install.sh'
            subprocess.run(['sh', str(installer), '--prefix=' + str(prefix), '--disable-ldconfig'], check=True)
    subprocess.run([str(prefix / 'bin/rustc'), '--version'], check=True)
    print('Add this directory to PATH before building Preview: ' + str(prefix / 'bin'))

if __name__ == '__main__': main()
