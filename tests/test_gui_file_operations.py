# SPDX-FileCopyrightText: 2026 JokanderX
# SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
import subprocess
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from gui_test_support import clipboard_has_file, select_and_copy, wait_until


class GuiReadinessTests(unittest.TestCase):
    def setUp(self):
        self.now = 0

    def sleep(self, seconds):
        self.now += seconds

    def test_delayed_file_listing_retries_until_exact_clipboard_file(self):
        observations = iter([(1, ''), (0, 'file:///wrong.txt'),
                             (0, 'file:///fixture.txt\r\n')])
        actions = []

        def clipboard():
            code, text = next(observations)
            return subprocess.CompletedProcess([], code, text, '')

        attempts = select_and_copy('file:///fixture.txt', select=lambda:actions.append('select'),
                                   copy=lambda:actions.append('copy'), clipboard=clipboard,
                                   alive=lambda:True, clock=lambda:self.now, sleep=self.sleep)
        self.assertEqual(attempts, 3)
        self.assertEqual(actions, ['select', 'copy'] * 3)

    def test_empty_clipboard_never_counts_as_success(self):
        with self.assertRaisesRegex(RuntimeError, 'source selection/copy readiness'):
            select_and_copy('file:///fixture.txt', select=lambda:None, copy=lambda:None,
                            clipboard=lambda:subprocess.CompletedProcess([], 1, '', ''),
                            alive=lambda:True, timeout=1, clock=lambda:self.now, sleep=self.sleep)

    def test_clipboard_with_extra_file_is_rejected(self):
        self.assertFalse(clipboard_has_file(subprocess.CompletedProcess([], 0,
                         'file:///fixture.txt\nfile:///unrelated.txt\n', ''), 'file:///fixture.txt'))

    def test_clipboard_command_failure_is_rejected_even_with_stale_stdout(self):
        self.assertFalse(clipboard_has_file(subprocess.CompletedProcess([], 1,
                         'file:///fixture.txt', ''), 'file:///fixture.txt'))

    def test_application_exit_cannot_be_reported_as_ready(self):
        with self.assertRaisesRegex(RuntimeError, 'Application exited'):
            wait_until(lambda:True, 'main window', alive=lambda:False)

    def test_navigation_waits_for_the_requested_destination(self):
        titles = iter(['source \u2014 Winix Explorer', 'destination \u2014 Winix Explorer'])
        wait_until(lambda:next(titles).startswith('destination \u2014 '), 'navigation',
                   alive=lambda:True, clock=lambda:self.now, sleep=self.sleep)
        self.assertGreater(self.now, 0)
