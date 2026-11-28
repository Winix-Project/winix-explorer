# SPDX-License-Identifier: GPL-3.0-or-later
"""The RPM source must contain exact inputs and refuse incomplete publication."""
import hashlib
import importlib.util
from pathlib import Path
import sys
import shutil
import subprocess
import tarfile
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
spec = importlib.util.spec_from_file_location('fedora_builder', ROOT / 'tools/build-fedora-package.py')
builder = importlib.util.module_from_spec(spec)
spec.loader.exec_module(builder)
from fedora_compatibility import FFMPEG_41_SONAMES, inspect_compatibility


class FedoraSourceTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix='winix-fedora-source-')
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        self.host = self.root / 'host'
        self.host.mkdir()
        (self.host / 'CMakeLists.txt').write_text('project(VerifiedFixture)\n')
        self.archive = self.root / 'source.tar.xz'

    def test_exact_host_bytes_and_checked_source_survive_archive(self):
        data = b'// synthetic source\n'
        (self.host / 'example.cpp').write_bytes(data)
        (self.host / '.pc').mkdir()
        (self.host / '.pc/local').write_text('local patch state')
        manifest = builder.source_archive(self.host, self.archive)
        with tarfile.open(self.archive) as archive:
            self.assertEqual(archive.extractfile('WinixExplorer/host-source/example.cpp').read(), data)
            self.assertIn('WinixExplorer/tools/fedora-stage.py', archive.getnames())
            self.assertFalse(any('/.pc/' in name or 'COMMAND-REVIEW.docx' in name for name in archive.getnames()))
            for item in archive.getmembers():
                self.assertEqual((item.uid, item.gid, item.mtime), (0, 0, 0))
        self.assertEqual(manifest['host-source/example.cpp'], hashlib.sha256(data).hexdigest())

    def test_host_symlink_escape_does_not_publish_partial_source(self):
        (self.host / 'escape').symlink_to('/etc/passwd')
        with self.assertRaisesRegex(ValueError, 'host-source symlink'):
            builder.source_archive(self.host, self.archive)
        self.assertFalse(self.archive.exists())

    def test_existing_archive_is_preserved(self):
        self.archive.write_bytes(b'existing evidence')
        with self.assertRaisesRegex(ValueError, 'existing source archive'):
            builder.source_archive(self.host, self.archive)
        self.assertEqual(self.archive.read_bytes(), b'existing evidence')

    def test_refresh_keeps_compilation_cache_and_removes_deleted_source(self):
        tree = self.root / 'cached'
        tree.mkdir()
        (tree / 'old.cpp').write_bytes(b'old source')
        (tree / 'removed.cpp').write_bytes(b'removed source')
        (tree / 'build').mkdir()
        (tree / 'build/compiled.o').write_bytes(b'cached native object')
        previous = {name: hashlib.sha256((tree / name).read_bytes()).hexdigest()
                    for name in ['old.cpp', 'removed.cpp']}
        current = {'old.cpp': hashlib.sha256(b'new source').hexdigest()}
        with tarfile.open(self.archive, 'w') as archive:
            import io
            entry = tarfile.TarInfo('WinixExplorer/old.cpp')
            entry.size = len(b'new source')
            archive.addfile(entry, io.BytesIO(b'new source'))
        builder.refresh_tree(tree, self.archive, previous, current)
        self.assertEqual((tree / 'old.cpp').read_bytes(), b'new source')
        self.assertFalse((tree / 'removed.cpp').exists())
        self.assertEqual((tree / 'build/compiled.o').read_bytes(), b'cached native object')

    def test_refresh_refuses_unreviewed_cache_source_mutation(self):
        tree = self.root / 'cached'
        tree.mkdir()
        (tree / 'old.cpp').write_bytes(b'outside mutation')
        previous = {'old.cpp': hashlib.sha256(b'approved source').hexdigest()}
        with self.assertRaisesRegex(ValueError, 'modified outside the builder'):
            builder.refresh_tree(tree, self.archive, previous, {})
        self.assertEqual((tree / 'old.cpp').read_bytes(), b'outside mutation')


@unittest.skipUnless(shutil.which('gcc') and shutil.which('readelf'), 'ELF toolchain required')
class FedoraBaselineTests(unittest.TestCase):
    def payload(self, root, *, glibc='2.38', qt='6.8', avcodec=61):
        provider = root / 'provider.c'
        provider.write_text('void baseline_glibc(void) {}\nvoid baseline_qt(void) {}\n')
        versions = root / 'provider.map'
        versions.write_text(f'GLIBC_{glibc} {{ global: baseline_glibc; }};\n'
                            f'Qt_{qt} {{ global: baseline_qt; local: *; }};\n')
        library = root / 'libbaseline-test.so'
        subprocess.run(['gcc', '-shared', '-nostdlib', '-fPIC', str(provider),
                        '-Wl,--version-script=' + str(versions), '-o', str(library)], check=True)
        empty = root / 'empty.c'
        empty.write_text('void test_only_provider(void) {}\n')
        libraries = []
        for name, abi in FFMPEG_41_SONAMES.items():
            soname = name + '.so.' + str(avcodec if name == 'libavcodec' else abi)
            target = root / soname
            subprocess.run(['gcc', '-shared', '-nostdlib', '-fPIC', str(empty),
                            '-Wl,-soname,' + soname, '-o', str(target)], check=True)
            libraries.append(str(target))
        caller = root / 'caller.c'
        caller.write_text('void baseline_glibc(void); void baseline_qt(void);\n'
                          'void probe(void) { baseline_glibc(); baseline_qt(); }\n')
        result = root / 'payload.so'
        subprocess.run(['gcc', '-shared', '-nostdlib', '-fPIC', str(caller),
                        '-Wl,--no-as-needed', str(library), *libraries, '-o', str(result)], check=True)
        return result

    def test_baseline_accepts_older_symbols_and_rejects_newer_native_imports(self):
        for parameters, error in [({}, None), ({'glibc': '2.44'}, 'glibc'),
                                  ({'qt': '6.11'}, 'Qt'), ({'avcodec': 63}, 'FFmpeg')]:
            with self.subTest(parameters=parameters), tempfile.TemporaryDirectory() as temporary:
                payload = self.payload(Path(temporary), **parameters)
                if error:
                    with self.assertRaisesRegex(ValueError, error):
                        inspect_compatibility([payload], 41)
                else:
                    result = inspect_compatibility([payload], 41)
                    self.assertEqual(result['glibc_versions'], ['2.38'])
                    self.assertEqual(result['qt_versions'], ['6.8'])

    def test_newer_native_target_does_not_masquerade_as_baseline(self):
        with tempfile.TemporaryDirectory() as temporary:
            payload = self.payload(Path(temporary), glibc='2.44', qt='6.11', avcodec=63)
            result = inspect_compatibility([payload], 45)
            self.assertEqual(result['target_fedora'], 45)
            self.assertIn('libavcodec.so.63', result['ffmpeg_sonames'])


if __name__ == '__main__':
    unittest.main()
