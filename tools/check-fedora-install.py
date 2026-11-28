#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Check the installed Fedora runtime in a disposable ordinary-user profile."""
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
    status = subprocess.check_output(['rpm', '-q', '--qf', '%{ARCH}\n%{VERSION}-%{RELEASE}\n', package],
                                     text=True).splitlines()
    if status[0] != 'x86_64':
        raise RuntimeError('The x86_64 package is not installed')
    names = subprocess.check_output(['rpm', '-ql', package], text=True).splitlines()
    check_runtime(names, status[1], status[0], args.output)


if __name__ == '__main__':
    main()
