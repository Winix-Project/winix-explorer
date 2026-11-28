#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the shared release test matrix or the isolated native startup check."""
import argparse
from pathlib import Path

from release_checks import inspect_package, matrix, wayland_startup
from release_config import ROOT, identity, write_json


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('check', choices=('archive', 'matrix', 'wayland'))
    parser.add_argument('--source-root', type=Path, default=ROOT)
    parser.add_argument('--build-root', type=Path)
    parser.add_argument('--extracted', type=Path)
    parser.add_argument('--stage', type=Path)
    parser.add_argument('--package', type=Path)
    parser.add_argument('--control', type=Path)
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    if args.check == 'archive':
        if not all((args.package, args.extracted, args.control)):
            parser.error('archive requires --package, --extracted and --control')
        write_json(args.output, inspect_package(args.package, args.extracted, args.control, identity(args.source_root)))
    elif args.check == 'wayland':
        wayland_startup(args.output)
    else:
        if not all((args.build_root, args.extracted, args.stage)):
            parser.error('matrix requires --build-root, --extracted and --stage')
        matrix(args.source_root.resolve(), args.build_root.resolve(), args.extracted.resolve(),
               args.stage.resolve(), args.output.resolve())


if __name__ == '__main__':
    main()
