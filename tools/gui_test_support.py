# SPDX-FileCopyrightText: 2026 JokanderX
# SPDX-License-Identifier: GPL-3.0-or-later
"""Readiness checks for GUI automation; never infer readiness from a delay."""
import time


def wait_until(predicate, label, *, alive, timeout=20, clock=time.monotonic, sleep=time.sleep):
    deadline = clock() + timeout
    while clock() < deadline:
        if not alive():
            raise RuntimeError('Application exited: ' + label)
        if predicate():
            return
        sleep(.2)
    raise RuntimeError('Timed out: ' + label)


def clipboard_has_file(result, expected_uri):
    if result.returncode:
        return False
    uris = [line.strip() for line in result.stdout.splitlines()
            if line.strip() and not line.startswith('#')]
    return uris == [expected_uri]


def select_and_copy(expected_uri, *, select, copy, clipboard, alive, timeout=20,
                    clock=time.monotonic, sleep=time.sleep, label='source selection/copy readiness'):
    """Retry selection while the asynchronous file listing is still empty.

    A visible top-level window does not imply that Ctrl+A selected an item.
    Require the exact file URI before navigating away or attempting Paste.
    """
    attempts = 0

    def ready():
        nonlocal attempts
        attempts += 1
        select()
        copy()
        return clipboard_has_file(clipboard(), expected_uri)

    wait_until(ready, label, alive=alive,
               timeout=timeout, clock=clock, sleep=sleep)
    return attempts
