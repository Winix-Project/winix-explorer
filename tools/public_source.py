#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Shared public-source inventory; never reads local historical Word artifacts."""
from pathlib import Path
import subprocess

PRIVATE_FILES = {
    'README.old.md', 'features.full.md',
    'context-menu/COMMAND-REVIEW.docx', 'context-menu/Bx-menus-wide.png',
    'docs/local-build.md', 'docs/rename-report.md', 'docs/retained-evidence.md',
    'changes/patches/kio-navigation-experimental.patch', 'changes/patches/smb-cached-account.patch',
}

PRIVATE_SUFFIXES = {
    '.pyc', '.pyo', '.o', '.a', '.so', '.log', '.deb', '.rpm', '.qcow2',
    '.vdi', '.vmdk', '.iso', '.pem', '.key', '.swp', '.swo',
}
PRIVATE_DIRECTORIES = {
    'work', 'dist', '.git', '.idea', '.vscode', '.ssh',
    '__pycache__', '.pytest_cache', '.mypy_cache', 'CMakeFiles',
}

def private(name):
    path = Path(name)
    parts = path.parts
    return (not parts or '..' in parts or path.is_absolute() or name in PRIVATE_FILES
            or path.name.casefold() in {'agents.md', 'agents.override.md'}
            or any(part in PRIVATE_DIRECTORIES for part in parts)
            or name.startswith(('docs/evidence/', 'docs/full-audit-', 'changes/additions/assets/branding/archive/'))
            or path.suffix in PRIVATE_SUFFIXES or '.so.' in path.name
            or path.name in {'id_rsa', 'id_ed25519', 'CMakeCache.txt', 'compile_commands.json', '.DS_Store'}
            or (path.name.startswith('.env') and path.name != '.env.example')
            or parts[0].startswith(('build', 'install')))

def inventory(root):
    if (root / '.git').exists():
        output = subprocess.check_output(['git', '-C', str(root), 'ls-files', '--cached', '--others', '--exclude-standard', '-z'])
        return sorted(set(x.decode('utf-8') for x in output.split(b'\0') if x))
    # Exports contain no Git metadata; include every file so injected files cannot hide.
    return sorted(str(p.relative_to(root)) for p in root.rglob('*')
                  if '.git' not in p.relative_to(root).parts and (p.is_file() or p.is_symlink()))
