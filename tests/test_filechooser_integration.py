# SPDX-License-Identifier: GPL-2.0-or-later
"""Exercise opt-in routing and rollback using disposable desktop profiles."""
import importlib.util
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

SCRIPT = Path(__file__).resolve().parents[1] / 'changes/additions/src/filechooser/integration.py'
spec = importlib.util.spec_from_file_location('chooser_integration', SCRIPT)
integration = importlib.util.module_from_spec(spec)
spec.loader.exec_module(integration)


class FileChooserIntegrationTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix='winix-chooser-routing-')
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        self.env = patch.dict(os.environ, {
            'XDG_CONFIG_HOME': str(self.root / 'config'), 'XDG_DATA_HOME': str(self.root / 'data'),
            'XDG_STATE_HOME': str(self.root / 'state'), 'XDG_CURRENT_DESKTOP': 'KDE',
            'XDG_CONFIG_DIRS': str(self.root / 'system-config'), 'XDG_DATA_DIRS': str(self.root / 'system-data'),
            'QT_PLUGIN_PATH': str(self.root / 'plugins'),
        })
        self.env.start(); self.addCleanup(self.env.stop)
        self.routing = integration.Integration()
        self.vm_template = self.root / 'system-data/applications/virt-manager.desktop'
        self.vm_template.parent.mkdir(parents=True)
        self.vm_template.write_text('[Desktop Entry]\nName=Virtual Machine Manager\nName[ar]=مدير الآلات\nExec=virt-manager\nType=Application\n\n[Desktop Action test]\nExec=virt-manager --help\n')
        shared = self.root / 'system-config/xdg-desktop-portal/kde-portals.conf'
        shared.parent.mkdir(parents=True)
        shared.write_text('[preferred]\ndefault=kde\norg.freedesktop.impl.portal.ScreenCast=kde\n')
        provider = self.root / 'libexec/winixexplorer-filechooser'
        provider.parent.mkdir(); provider.write_text('#!/bin/sh\nexit 0\n'); provider.chmod(0o755)
        self.location = patch.object(integration, '__file__', str(provider.with_name('integration.py')))
        self.location.start(); self.addCleanup(self.location.stop)
        plugin = self.root / 'plugins/platformthemes/libqxdgdesktopportal.so'
        plugin.parent.mkdir(parents=True); plugin.touch()

    def test_off_by_default_and_exact_new_profile_rollback(self):
        self.assertFalse(self.routing.status()['enabled'])
        self.routing.configure(True, False)
        self.assertEqual(integration.preference(self.routing.target.read_text()), 'winix')
        self.assertIn('default=kde', self.routing.target.read_text())
        self.assertIn('ScreenCast=kde', self.routing.target.read_text())
        self.routing.configure(False, False)
        self.assertFalse(self.routing.target.exists())
        self.assertFalse(self.routing.status()['enabled'])

    def test_existing_configuration_is_restored_byte_for_byte(self):
        self.routing.target.parent.mkdir(parents=True)
        original = '# Preserve comments\n[preferred]\ndefault=kde\n' + integration.KEY + '=gtk;kde;\n\n[other]\nsetting=value\n'
        self.routing.target.write_text(original)
        self.routing.configure(True, False)
        self.routing.configure(True, True)
        self.routing.configure(True, True)
        self.routing.configure(False, False)
        self.assertEqual(self.routing.target.read_text(), original)
        self.assertFalse(self.routing.env_file.exists())
        self.assertFalse(self.routing.plasma_file.exists())

    def test_later_unrelated_changes_survive_disable(self):
        self.routing.configure(True, False)
        self.routing.target.write_text(self.routing.target.read_text() + '\n[other]\nadded=keep\n')
        self.routing.configure(False, False)
        text = self.routing.target.read_text()
        self.assertIsNone(integration.preference(text))
        self.assertIn('added=keep', text)
        self.assertIn('default=kde', text)

    def test_later_provider_change_is_not_overwritten(self):
        self.routing.configure(True, False)
        changed = integration.set_preference(self.routing.target.read_text(), 'gtk')
        self.routing.target.write_text(changed)
        self.routing.configure(False, False)
        self.assertEqual(self.routing.target.read_text(), changed)

    def test_later_comments_survive_option_changes_and_disable(self):
        self.routing.configure(True, False)
        self.routing.target.write_text(self.routing.target.read_text() + '# Added later\n')
        self.routing.configure(True, True)
        self.routing.configure(False, False)
        self.assertIn('# Added later', self.routing.target.read_text())
        self.assertIsNone(integration.preference(self.routing.target.read_text()))

    def test_reenable_remembers_new_external_provider(self):
        self.routing.configure(True, False)
        changed = integration.set_preference(self.routing.target.read_text(), 'gtk')
        self.routing.target.write_text(changed)
        self.routing.configure(True, False)
        self.routing.configure(False, False)
        self.assertEqual(self.routing.target.read_text(), changed)

    def test_failed_option_change_preserves_enabled_installation(self):
        self.routing.configure(True, False)
        before = self.routing.target.read_text()
        real_atomic = integration.atomic
        def failing_atomic(path, text):
            if path == self.routing.env_file:
                raise OSError('synthetic write failure')
            real_atomic(path, text)
        with patch.object(integration, 'atomic', failing_atomic):
            with self.assertRaises(OSError):
                self.routing.configure(True, True)
        self.assertEqual(self.routing.target.read_text(), before)
        self.assertTrue(self.routing.status()['enabled'])
        self.assertFalse(self.routing.env_file.exists())
        self.routing.configure(False, False)
        self.assertFalse(self.routing.target.exists())

    def test_toolkit_routing_is_separate_and_reversible(self):
        self.routing.configure(True, False)
        self.assertFalse(self.routing.env_file.exists())
        self.routing.configure(True, True)
        self.assertIn('GTK_USE_PORTAL=1', self.routing.env_file.read_text())
        self.assertTrue(self.routing.status()['toolkits'])
        self.routing.configure(True, False)
        self.assertTrue(self.routing.status()['enabled'])
        self.assertFalse(self.routing.env_file.exists())
        self.routing.configure(False, False)

    def test_virt_manager_launcher_follows_toolkit_option(self):
        self.routing.configure(True, False)
        self.assertFalse(self.routing.vm_launcher.exists())
        self.routing.configure(True, True)
        text = self.routing.vm_launcher.read_text()
        self.assertIn('Exec=/usr/bin/env GTK_USE_PORTAL=1 virt-manager\n', text)
        self.assertIn('Name[ar]=مدير الآلات', text)
        self.assertIn('[Desktop Action test]\nExec=virt-manager --help', text)
        self.routing.configure(True, True)
        self.assertEqual(self.routing.vm_launcher.read_text(), text)
        self.routing.configure(True, False)
        self.assertFalse(self.routing.vm_launcher.exists())
        self.assertTrue(self.routing.status()['enabled'])

    def test_existing_virt_manager_launcher_restored_exactly(self):
        self.routing.vm_launcher.parent.mkdir(parents=True)
        original = '# User launcher\n[Desktop Entry]\nName=My VM manager\nExec=virt-manager --connect "test:///default"\nType=Application\n'
        self.routing.vm_launcher.write_text(original)
        self.routing.configure(True, True)
        self.assertIn('GTK_USE_PORTAL=1 virt-manager --connect "test:///default"', self.routing.vm_launcher.read_text())
        self.routing.configure(False, False)
        self.assertEqual(self.routing.vm_launcher.read_text(), original)

    def test_later_launcher_edits_survive_without_forcing_portal(self):
        self.routing.configure(True, True)
        self.routing.vm_launcher.write_text(self.routing.vm_launcher.read_text().replace('Name=Virtual Machine Manager', 'Name=My edited manager') + '# Keep this\n')
        self.routing.configure(False, False)
        text = self.routing.vm_launcher.read_text()
        self.assertIn('Name=My edited manager', text)
        self.assertIn('# Keep this', text)
        self.assertNotIn('GTK_USE_PORTAL=1', text)
        self.assertIn('Exec=virt-manager\n', text)

    def test_launcher_failure_rolls_back_new_routing(self):
        real_atomic = integration.atomic
        def failing_atomic(path, text):
            if path == self.routing.vm_launcher:
                raise OSError('synthetic launcher write failure')
            real_atomic(path, text)
        with patch.object(integration, 'atomic', failing_atomic):
            with self.assertRaises(OSError):
                self.routing.configure(True, True)
        self.assertFalse(self.routing.target.exists())
        self.assertFalse(self.routing.env_file.exists())
        self.assertFalse(self.routing.plasma_file.exists())
        self.assertFalse(self.routing.vm_launcher.exists())
        self.assertFalse(self.routing.status()['enabled'])

    def test_absent_virt_manager_does_not_create_launcher(self):
        self.vm_template.unlink()
        self.routing.configure(True, True)
        self.assertFalse(self.routing.vm_launcher.exists())
        self.assertTrue(self.routing.status()['toolkits'])

    def test_symlink_virt_manager_launcher_rejected_before_writes(self):
        self.routing.vm_launcher.parent.mkdir(parents=True)
        self.routing.vm_launcher.symlink_to(self.vm_template)
        with self.assertRaisesRegex(ValueError, 'symbolic-link'):
            self.routing.configure(True, True)
        self.assertFalse(self.routing.target.exists())
        self.routing.configure(True, False)
        self.assertTrue(self.routing.status()['enabled'])
        self.assertFalse(self.routing.status()['toolkits'])

    def test_unowned_environment_file_is_never_replaced(self):
        self.routing.env_file.parent.mkdir(parents=True)
        self.routing.env_file.write_text('USER_SETTING=keep\n')
        with self.assertRaisesRegex(ValueError, 'already exists'):
            self.routing.configure(True, True)
        self.assertEqual(self.routing.env_file.read_text(), 'USER_SETTING=keep\n')
        self.assertFalse(self.routing.target.exists())

    def test_external_routing_comments_survive_without_leaving_routing_enabled(self):
        self.routing.configure(True, True)
        self.routing.env_file.write_text(self.routing.env_file.read_text() + '# Keep this comment\nOTHER=value\n')
        self.routing.plasma_file.write_text(self.routing.plasma_file.read_text().replace('GTK_USE_PORTAL=1', 'GTK_USE_PORTAL=0'))
        self.routing.configure(False, False)
        self.assertEqual(self.routing.env_file.read_text(), '# Keep this comment\nOTHER=value\n')
        self.assertIn('GTK_USE_PORTAL=0', self.routing.plasma_file.read_text())
        self.assertNotIn('QT_QPA_PLATFORMTHEME=', self.routing.plasma_file.read_text())

    def test_symlink_configuration_is_rejected(self):
        self.routing.target.parent.mkdir(parents=True)
        outside = self.root / 'outside'; outside.write_text('[preferred]\ndefault=gtk\n')
        self.routing.target.symlink_to(outside)
        with self.assertRaisesRegex(ValueError, 'symbolic-link'):
            self.routing.configure(True, False)
        self.assertEqual(outside.read_text(), '[preferred]\ndefault=gtk\n')

    def test_malformed_configuration_is_rejected_without_changes(self):
        self.routing.target.parent.mkdir(parents=True)
        original = '[preferred]\ndefault=kde\ndefault=gtk\n'
        self.routing.target.write_text(original)
        with self.assertRaises(integration.configparser.Error):
            self.routing.configure(True, False)
        self.assertEqual(self.routing.target.read_text(), original)

    def test_invalid_saved_rollback_path_is_rejected(self):
        self.routing.configure(True, False)
        state = self.routing.read_state()
        unrelated = self.root / 'unrelated'; unrelated.write_text('keep')
        state['files'][str(unrelated)] = {'before': None, 'applied': 'keep'}
        self.routing.save_state(state)
        with self.assertRaisesRegex(ValueError, 'Invalid saved'):
            self.routing.configure(False, False)
        self.assertEqual(unrelated.read_text(), 'keep')


if __name__ == '__main__':
    unittest.main()
