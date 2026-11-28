#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Check the installed Debian runtime in a disposable ordinary-user profile."""
import argparse
from pathlib import Path
import subprocess

from installed_runtime import check_runtime
from release_config import product_metadata


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    package = product_metadata()['package']
    status = subprocess.check_output(['dpkg-query', '-W', '-f=${Status}\n${Architecture}\n${Version}\n', package], text=True).splitlines()
    if status[:2] != ['install ok installed', 'amd64']:
        raise RuntimeError('The amd64 package is not installed')
    names = subprocess.check_output(['dpkg-query', '-L', package], text=True).splitlines()
    check_runtime(names, status[2], 'amd64', args.output)


if __name__ == '__main__':
    main()
