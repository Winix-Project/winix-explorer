# SPDX-License-Identifier: GPL-3.0-or-later
"""Reject incomplete, wrong-architecture or unsafe binary payloads."""
from pathlib import Path
import importlib.util
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / 'tools'))
from debian_package import (REQUIRED, elf_files, install_apparmor, payload_files,
                            runtime_copy, runtime_text, validate_runtime)

spec = importlib.util.spec_from_file_location('debian_builder', Path(__file__).resolve().parent.parent / 'tools/build-debian-package.py')
builder = importlib.util.module_from_spec(spec)
spec.loader.exec_module(builder)


class DebianPayloadTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix='winix-package-test-')
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name) / 'root'
        for name in REQUIRED:
            path = self.root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            if name == 'usr/bin/winix-explorer':
                path.symlink_to('winixexplorer')
                continue
            if runtime_text(name):
                path.write_text('# synthetic fixture\n')
            else:
                shutil.copyfile('/usr/bin/true', path)
            path.chmod(0o755 if name.startswith(('usr/bin/', 'usr/libexec/')) else 0o644)

    def test_complete_private_payload_is_accepted(self):
        self.assertTrue(validate_runtime(self.root))

    def test_missing_addon_is_rejected(self):
        (self.root / 'usr/lib/winixexplorer/plugins/winixexplorer/ribbon.so').unlink()
        with self.assertRaisesRegex(ValueError, 'Incomplete full package'):
            validate_runtime(self.root)

    def test_selinux_target_omits_only_the_apparmor_conffile(self):
        (self.root / 'etc/apparmor.d/winix-preview-bwrap').unlink()
        with self.assertRaisesRegex(ValueError, 'Incomplete full package'):
            validate_runtime(self.root)
        self.assertTrue(validate_runtime(self.root, require_apparmor=False))
        (self.root / 'usr/libexec/winixpreview/winixpreview-bwrap').unlink()
        with self.assertRaisesRegex(ValueError, 'Incomplete full package'):
            validate_runtime(self.root, require_apparmor=False)

    def test_private_sandbox_is_required_and_cannot_replace_system_tool(self):
        helper = self.root / 'usr/libexec/winixpreview/winixpreview-bwrap'
        helper.unlink()
        with self.assertRaisesRegex(ValueError, 'Incomplete full package'):
            validate_runtime(self.root)
        shutil.copyfile('/usr/bin/true', helper)
        helper.chmod(0o755)
        system = self.root / 'usr/bin/bwrap'
        shutil.copyfile('/usr/bin/true', system)
        with self.assertRaisesRegex(ValueError, 'System Bubblewrap path'):
            validate_runtime(self.root)

    def test_apparmor_policy_and_hooks_are_owned_without_global_settings(self):
        policy = self.root / 'usr/share/winixpreview/apparmor/winix-preview-bwrap'
        policy.parent.mkdir(parents=True, exist_ok=True)
        policy.write_text('profile winix-preview-bwrap /usr/libexec/winixpreview/winixpreview-bwrap {}\n')
        source = Path(__file__).resolve().parent.parent
        install_apparmor(self.root, source)
        destination = self.root / 'etc/apparmor.d/winix-preview-bwrap'
        self.assertEqual(destination.read_bytes(), policy.read_bytes())
        self.assertIn(destination, payload_files(self.root))
        self.assertEqual((self.root / 'DEBIAN/conffiles').read_text(), '/etc/apparmor.d/winix-preview-bwrap\n')
        self.assertNotIn(self.root / 'DEBIAN/conffiles', payload_files(self.root))
        self.assertEqual(sorted(p.name for p in (self.root / 'etc').rglob('*') if p.is_file()), ['winix-preview-bwrap'])
        for name in ('postinst', 'postrm'):
            hook = self.root / 'DEBIAN' / name
            self.assertEqual(hook.stat().st_mode & 0o777, 0o755)
            subprocess.run(['sh', '-n', str(hook)], check=True)

    def test_private_qt_symbols_are_rejected(self):
        original = subprocess.check_output

        def readelf(command, **kwargs):
            if '--dyn-syms' in command and command[-1].endswith('/usr/bin/winixexplorer'):
                return '  1: 0000000000000000 0 FUNC GLOBAL DEFAULT UND private_call@Qt_6_PRIVATE_API (2)\n'
            return original(command, **kwargs)

        with mock.patch('debian_package.subprocess.check_output', side_effect=readelf):
            with self.assertRaisesRegex(ValueError, 'Private Qt ABI in runtime payload'):
                validate_runtime(self.root)

    def test_generated_dependencies_keep_minimum_qt_without_private_pin(self):
        with mock.patch.object(builder.subprocess, 'check_output', return_value='shlibs:Depends=libqt6core6t64 (>= 6.8.2)\n') as query:
            dependencies = builder.binary_dependencies(self.root, self.root.parent)
        self.assertIn('libqt6core6t64 (>= 6.8.2)', dependencies)
        self.assertNotIn('qt6-base-private-abi', dependencies)
        self.assertNotIn('bubblewrap', dependencies)
        self.assertEqual(query.call_count, 1)
        self.assertEqual(query.call_args.args[0][0], 'dpkg-shlibdeps')

    @unittest.skipUnless(shutil.which('cc') and shutil.which('dpkg-shlibdeps'), 'Debian build tools are required')
    def test_real_ffmpeg_dependencies_use_the_tested_runtime_floor(self):
        source = self.root.parent / 'ffmpeg-probe.c'
        source.write_text('''unsigned avcodec_version(void);
unsigned avformat_version(void);
unsigned avutil_version(void);
unsigned swscale_version(void);
unsigned swresample_version(void);
int main(void) {
    return !(avcodec_version() && avformat_version() && avutil_version()
             && swscale_version() && swresample_version());
}
''')
        subprocess.run(['cc', str(source), '-o', str(self.root / 'usr/bin/ffmpeg-probe'),
                        '-l:libavcodec.so.61', '-l:libavformat.so.61', '-l:libavutil.so.59',
                        '-l:libswscale.so.8', '-l:libswresample.so.5'],
                       check=True, capture_output=True, text=True)
        dependencies = builder.binary_dependencies(self.root, self.root.parent).split(', ')
        for package in ('libavcodec61', 'libavformat61', 'libavutil59', 'libswscale8', 'libswresample5'):
            with self.subTest(package=package):
                self.assertEqual([value for value in dependencies if value.split()[0] == package],
                                 [package + ' (>= 7:7.1.1)'])
        self.assertTrue(any(value.startswith('libc6 (>= ') for value in dependencies))

    def test_qt_copy_relocations_in_host_and_chooser_are_rejected(self):
        original = subprocess.check_output
        for name in ('usr/bin/winixexplorer', 'usr/libexec/winixexplorer-filechooser'):
            def readelf(command, **kwargs):
                if '--relocs' in command and command[-1] == str(self.root / name):
                    return '0000 0000 R_X86_64_COPY 0000 _ZN7QObject16staticMetaObjectE@Qt_6 + 0\n'
                return original(command, **kwargs)

            with self.subTest(name=name), mock.patch('debian_package.subprocess.check_output', side_effect=readelf):
                with self.assertRaisesRegex(ValueError, 'Copied Qt data in Explorer executable'):
                    validate_runtime(self.root)

    def test_generated_private_qt_dependency_is_rejected(self):
        with mock.patch.object(builder.subprocess, 'check_output', return_value='shlibs:Depends=qt6-base-private-abi (= 6.8.2)\n'):
            with self.assertRaisesRegex(RuntimeError, 'unexpectedly requires a private Qt ABI'):
                builder.binary_dependencies(self.root, self.root.parent)

    def test_public_command_must_resolve_to_the_retained_executable(self):
        command = self.root / 'usr/bin/winix-explorer'
        command.unlink()
        command.symlink_to('winixpreview')
        with self.assertRaisesRegex(ValueError, 'Public winix-explorer command'):
            validate_runtime(self.root)

    def test_wrong_architecture_is_rejected(self):
        path = self.root / 'usr/bin/winixexplorer'
        data = bytearray(path.read_bytes())
        data[18:20] = (183).to_bytes(2, 'little')
        path.write_bytes(data)
        with self.assertRaisesRegex(ValueError, 'Non-amd64 ELF'):
            elf_files(self.root)

    def test_escape_symlink_is_rejected(self):
        (self.root / 'usr/lib/winixexplorer/escape.so').symlink_to('../../../../outside')
        with self.assertRaisesRegex(ValueError, 'Unsafe runtime symlink'):
            validate_runtime(self.root)

    def test_development_and_stock_dolphin_paths_are_rejected(self):
        for relative, error in [('usr/include/private.h', 'Development file'), ('usr/bin/dolphin', 'Stock Dolphin path')]:
            path = self.root / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text('synthetic fixture')
            with self.assertRaisesRegex(ValueError, error):
                validate_runtime(self.root)
            path.unlink()

    def test_setuid_payload_is_rejected(self):
        (self.root / 'usr/bin/winixexplorer').chmod(0o4755)
        with self.assertRaisesRegex(ValueError, 'Unsafe permissions'):
            validate_runtime(self.root)

    def test_runtime_copy_omits_sdk_and_keeps_runtime(self):
        for relative in ('usr/include/api.h', 'usr/lib/winixexplorer/libdev.a', 'usr/lib/winixexplorer/cmake/sdk/Targets.cmake'):
            path = self.root / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text('synthetic SDK fixture')
        destination = self.root.parent / 'runtime'
        self.root.chmod(0o700)
        runtime_copy(self.root, destination)
        self.assertEqual(destination.stat().st_mode & 0o777, 0o755)
        self.assertFalse((destination / 'usr/include').exists())
        self.assertFalse(any(destination.rglob('*.a')))
        self.assertTrue(validate_runtime(destination))


if __name__ == '__main__': unittest.main()
