# SPDX-License-Identifier: GPL-2.0-or-later

import importlib.util
import os
from pathlib import Path
import stat
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.dont_write_bytecode = True
spec = importlib.util.spec_from_file_location("networkmounthelper", sys.argv.pop(1))
helper = importlib.util.module_from_spec(spec)
spec.loader.exec_module(helper)


class NetworkMountHelperTest(unittest.TestCase):
    target = b"/mnt/fixture"
    expected = (b"smb", b"//server/fixture")
    kept = b"# comment\n/dev/root / ext4 defaults 0 1\n"
    entry = b"//server/fixture /mnt/fixture cifs noauto 0 0\n"

    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.fstab = Path(directory.name) / "fstab"
        config = patch.object(helper, "FSTAB", self.fstab)
        config.start()
        self.addCleanup(config.stop)
        unmount = patch.object(helper, "unmount")
        self.unmount = unmount.start()
        self.addCleanup(unmount.stop)
        self.fstab.write_bytes(self.kept + self.entry)
        self.fstab.chmod(0o600)

    def test_preserves_unrelated_entries_and_permissions(self):
        self.fstab.chmod(0o640)
        helper.remove_fstab(self.target, self.expected)
        self.assertEqual(self.fstab.read_bytes(), self.kept)
        self.assertEqual(stat.S_IMODE(self.fstab.stat().st_mode), 0o640)

    def test_refuses_writable_definition(self):
        self.fstab.chmod(0o666)
        with self.assertRaises(ValueError):
            helper.remove_fstab(self.target, self.expected)
        self.unmount.assert_not_called()

    def test_refuses_non_regular_definition(self):
        self.fstab.unlink()
        os.mkfifo(self.fstab, 0o600)
        with self.assertRaises(ValueError):
            helper.remove_fstab(self.target, self.expected)
        self.unmount.assert_not_called()

    def test_detects_identical_content_on_a_replaced_inode(self):
        def replace_definition(*args):
            replacement = self.fstab.with_name("replacement")
            replacement.write_bytes(self.kept + self.entry)
            replacement.replace(self.fstab)

        self.unmount.side_effect = replace_definition
        with self.assertRaises(ValueError):
            helper.remove_fstab(self.target, self.expected)
        self.assertEqual(self.fstab.read_bytes(), self.kept + self.entry)

    def test_updates_only_source_and_preserves_options(self):
        entry = b"  //server/fixture\t/mnt/fixture cifs noauto,credentials=/root/secret,ro 0 0 # retained\n"
        self.fstab.write_bytes(self.kept + entry)
        self.fstab.chmod(0o640)
        helper.remove_fstab(self.target, self.expected, b"//new-server/share with space")
        self.assertEqual(self.fstab.read_bytes(), self.kept + entry.replace(b"//server/fixture", b"//new-server/share\\040with\\040space"))
        self.assertEqual(stat.S_IMODE(self.fstab.stat().st_mode), 0o640)
        self.unmount.assert_called_once_with(self.target, self.expected)

    def test_update_refuses_ambiguous_or_changed_definitions(self):
        for content in (self.entry * 2, self.entry.replace(b"//server/fixture", b"//other/fixture")):
            self.fstab.write_bytes(content)
            with self.assertRaises(ValueError):
                helper.remove_fstab(self.target, self.expected, b"//new/share")
            self.assertEqual(self.fstab.read_bytes(), content)
        self.unmount.assert_not_called()

    def test_busy_update_retains_definition(self):
        self.unmount.side_effect = OSError("busy")
        with self.assertRaises(OSError):
            helper.remove_fstab(self.target, self.expected, b"//new/share")
        self.assertEqual(self.fstab.read_bytes(), self.kept + self.entry)

    def test_legacy_sshfs_keeps_its_fuse_dispatch_prefix(self):
        self.fstab.write_bytes(b"sshfs#user@host:/old /mnt/fixture fuse noauto,user,ro 0 0\n")
        helper.remove_fstab(self.target, (b"sshfs", b"user@host:/old"), b"user@new:/share")
        self.assertEqual(self.fstab.read_bytes(), b"sshfs#user@new:/share /mnt/fixture fuse noauto,user,ro 0 0\n")

    def test_rejects_source_injection(self):
        for source in (b"//host/share\n/dev/root / ext4 defaults", b"//user:password@host/share", b"//host", b"-oallow_other"):
            with self.assertRaises(ValueError):
                helper.validate_source(source, b"cifs")
        helper.validate_source(b"//host/share with space", b"cifs")
        helper.validate_source(b"user@[::1]:/share", b"fuse.sshfs")

    def test_unit_update_preserves_other_settings(self):
        unit = "mnt-fixture.mount"
        fragment = self.fstab.with_name(unit)
        original = b"[Unit]\nDescription=Keep me\n[Mount]\nWhat=//server/fixture\nWhere=/mnt/fixture\nType=cifs\nOptions=credentials=/root/secret,ro\n[Install]\nWantedBy=multi-user.target\n"
        fragment.write_bytes(original)
        fragment.chmod(0o640)
        properties = f"Id={unit}\nFragmentPath={fragment}\nWhere=/mnt/fixture\nWhat=//server/fixture\nType=cifs\n"
        with patch.object(helper, "UNIT_DIRECTORY", fragment.parent), patch.object(helper, "systemctl", return_value=properties) as command:
            helper.remove_unit(unit, self.target, self.expected, b"//new/share %n")
        self.assertEqual(fragment.read_bytes(), original.replace(b"What=//server/fixture", b"What=//new/share\\x20%%n"))
        self.assertEqual(stat.S_IMODE(fragment.stat().st_mode), 0o640)
        self.assertEqual(command.call_count, 1)

    def test_unit_update_rejects_dropins_and_continuations(self):
        unit = "mnt-fixture.mount"
        fragment = self.fstab.with_name(unit)
        fragment.write_bytes(b"[Mount]\nWhat=//server/\\\nfixture\n")
        fragment.chmod(0o600)
        properties = f"Id={unit}\nFragmentPath={fragment}\nWhere=/mnt/fixture\nWhat=//server/fixture\nType=cifs\n"
        with patch.object(helper, "UNIT_DIRECTORY", fragment.parent), patch.object(helper, "systemctl", return_value=properties):
            with self.assertRaises(ValueError):
                helper.remove_unit(unit, self.target, self.expected, b"//new/share")
        with patch.object(helper, "UNIT_DIRECTORY", fragment.parent), patch.object(helper, "systemctl", return_value=properties + "DropInPaths=/etc/override\n"):
            with self.assertRaises(ValueError):
                helper.remove_unit(unit, self.target, self.expected, b"//new/share")
        self.unmount.assert_not_called()


if __name__ == "__main__":
    unittest.main()
