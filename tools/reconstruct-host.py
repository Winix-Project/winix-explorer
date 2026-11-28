#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Reconstruct the host from pinned Debian inputs; download only with --download."""
import argparse
import hashlib
import http.client
import json
import lzma
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import time
import urllib.error
import urllib.request

ROOT = Path(__file__).resolve().parent.parent
MAX_DOWNLOAD_BYTES = 16 * 1024 * 1024


def checksum(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def download_input(url, destination, expected, attempts=3):
    """Keep cached files untouched and publish only a complete, verified download."""
    destination.parent.mkdir(parents=True, exist_ok=True)
    last_error = None
    for attempt in range(attempts):
        temporary = None
        try:
            with urllib.request.urlopen(url, timeout=60) as response:
                if not response.url.startswith('https://'):
                    raise ValueError('Source download redirected outside HTTPS')
                length = int(response.headers.get('Content-Length', '0'))
                if not 0 < length <= MAX_DOWNLOAD_BYTES:
                    raise ValueError('Unexpected source download size')
                # HTTPResponse.read() verifies Content-Length and raises on early EOF.
                data = response.read()
                if len(data) != length or hashlib.sha256(data).hexdigest() != expected:
                    raise ValueError('Downloaded source is incomplete or checksum-mismatched')
            with tempfile.NamedTemporaryFile(dir=destination.parent, delete=False) as output:
                temporary = Path(output.name)
                output.write(data)
                output.flush()
                os.fsync(output.fileno())
            os.link(temporary, destination)
            return
        except FileExistsError:
            raise RuntimeError('Source input appeared concurrently; verify it before retrying')
        except (OSError, urllib.error.URLError, http.client.IncompleteRead, ValueError) as error:
            last_error = error
            if attempt + 1 < attempts:
                time.sleep(attempt + 1)
        finally:
            if temporary is not None:
                temporary.unlink(missing_ok=True)
    raise RuntimeError('Verified source download failed: ' + destination.name) from last_error


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=ROOT / 'work/source')
    parser.add_argument('--inputs-dir', type=Path, default=ROOT / 'work/downloads')
    parser.add_argument('--download', action='store_true', help='Fetch missing pinned Debian inputs over HTTPS')
    parser.add_argument('--verify-only', action='store_true', help='Verify inputs without extracting source')
    args = parser.parse_args()
    destination = args.output.resolve()
    if not args.verify_only and (destination.exists() or destination.is_symlink()):
        parser.error('Destination already exists: ' + str(destination))
    manifest = json.loads((ROOT / 'tools/source-inputs.json').read_text())
    inputs = {entry['name']: entry['sha256'] for entry in manifest['files']}
    input_dir = args.inputs_dir.resolve()
    for name, expected in inputs.items():
        file = input_dir / name
        if file.is_symlink():
            parser.error('Refusing symbolic-link source input: ' + str(file))
        if not file.exists() and args.download:
            print('Downloading ' + name, flush=True)
            download_input(manifest['base_url'] + name, file, expected)
        if not file.is_file() or checksum(file) != expected:
            parser.error('Missing or checksum-mismatched input: ' + str(file)
                         + '. Use --download for missing inputs; preserve and investigate mismatched inputs.')
    if args.verify_only:
        print('All pinned Debian source inputs verified.')
        return
    with tempfile.TemporaryDirectory(prefix='winix-host-') as scratch:
        stage = Path(scratch) / 'source'
        subprocess.run(['dpkg-source', '--no-check', '-x', str(input_dir / manifest['files'][0]['name']), str(stage)], check=True)
        patch = Path(scratch) / 'host.patch'
        patch.write_bytes(lzma.decompress((ROOT / 'changes/patches/winixexplorer-host.patch.xz').read_bytes()))
        subprocess.run(['git', '-C', str(stage), 'apply', '--check', str(patch)], check=True)
        subprocess.run(['git', '-C', str(stage), 'apply', str(patch)], check=True)
        shutil.copytree(ROOT / 'changes/additions', stage, dirs_exist_ok=True, symlinks=True)
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copytree(stage, destination, symlinks=True)
    print(destination)


if __name__ == '__main__':
    main()
