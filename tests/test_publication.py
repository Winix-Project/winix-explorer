# SPDX-License-Identifier: GPL-2.0-or-later
"""Publication and helper safety regressions using synthetic temporary files."""
import importlib.util
import hashlib
import json
import lzma
from pathlib import Path
import shutil
import subprocess
import sys
import struct
import tempfile
import unittest
import zlib
from unittest import mock

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
spec = importlib.util.spec_from_file_location('publication_check', ROOT / 'tools/check-public-source.py')
checker = importlib.util.module_from_spec(spec)
spec.loader.exec_module(checker)
reconstruct_spec = importlib.util.spec_from_file_location('reconstruction', ROOT / 'tools/reconstruct-host.py')
reconstruction = importlib.util.module_from_spec(reconstruct_spec)
reconstruct_spec.loader.exec_module(reconstruction)
runner_spec = importlib.util.spec_from_file_location('audit_runner', ROOT / 'tools/run-audit-checks.py')
audit_runner = importlib.util.module_from_spec(runner_spec)
runner_spec.loader.exec_module(audit_runner)

class PublicationTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix='winix-publication-test-')
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)

    def test_private_media_and_external_links_are_rejected(self):
        (self.root / 'holiday.jpg').write_bytes(b'synthetic image fixture')
        (self.root / 'README.md').write_text('[local](../private/file.md)')
        errors = checker.check(self.root)['errors']
        self.assertTrue(any('unapproved media' in x for x in errors))
        self.assertTrue(any('local/private link' in x for x in errors))

    def test_source_symlink_is_rejected_without_following_it(self):
        (self.root / 'private.txt').write_text('synthetic')
        (self.root / 'link.txt').symlink_to('private.txt')
        self.assertTrue(any('must not follow symlinks' in x for x in checker.check(self.root)['errors']))

    def test_credential_pattern_is_reported_without_disclosing_value(self):
        fixture = 'ghp_' + 'A' * 36
        (self.root / 'config.txt').write_text(fixture)
        errors = checker.check(self.root)['errors']
        self.assertTrue(any('possible GitHub token' in x for x in errors))
        self.assertNotIn(fixture, json.dumps(errors))

    def test_clean_relative_documentation_is_accepted(self):
        (self.root / 'README.md').write_text('[guide](guide.md#guide)')
        (self.root / 'guide.md').write_text('# Guide\nSynthetic fixture.')
        self.assertEqual(checker.check(self.root)['errors'], [])

    def test_force_added_local_material_is_rejected_without_reading_it(self):
        subprocess.run(['git', 'init', '-q', str(self.root)], check=True)
        (self.root / '.gitignore').write_text('*.log\n*.deb\n*.pem\nwork/\nREADME.old.md\nfeatures.full.md\n')
        names = ['transfer.log', 'candidate.deb', 'secret.pem', 'work/profile.ini',
                 'README.old.md', 'features.full.md']
        # Local instruction files must be rejected before reading, even when force-added.
        names += ['AGENTS.md', 'agents.md', 'docs/AgEnTs.MD', 'nested/AGENTS.override.md', 'nested/agents.OVERRIDE.MD']
        for name in names:
            path = self.root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text('synthetic local-only fixture')
        subprocess.run(['git', '-C', str(self.root), 'add', '-f', '--', *names], check=True)
        original = Path.read_bytes
        def guarded_read(path):
            if str(path.relative_to(self.root)) in names:
                raise AssertionError('local-only content must not be read')
            return original(path)
        with mock.patch.object(Path, 'read_bytes', guarded_read):
            errors = checker.check(self.root)['errors']
        for name in names:
            self.assertIn(name + ': local-only file proposed for publication', errors)

    def test_safe_environment_example_can_be_published(self):
        (self.root / '.env.example').write_text('EXAMPLE_SETTING=synthetic\n')
        self.assertEqual(checker.check(self.root)['errors'], [])

    def screenshot_fixture(self, *, metadata=False):
        def chunk(kind, data):
            return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
        data = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 1, 1, 8, 2, 0, 0, 0))
        if metadata:
            data += chunk(b'tEXt', b'Comment\0synthetic private metadata')
        data += chunk(b'IDAT', zlib.compress(b'\0\0\0\0')) + chunk(b'IEND', b'')
        path = self.root / 'docs/images/screenshots/example.png'
        path.parent.mkdir(parents=True)
        path.write_bytes(data)
        approval = self.root / 'tools/approved-artwork.json'
        approval.parent.mkdir()
        approval.write_text(json.dumps({'readme_screenshots': {str(path.relative_to(self.root)): hashlib.sha256(data).hexdigest()}}))
        return path

    def test_reviewed_screenshot_is_accepted_but_changed_bytes_are_rejected(self):
        path = self.screenshot_fixture()
        self.assertEqual(checker.check(self.root)['errors'], [])
        path.write_bytes(path.read_bytes() + b'changed after review')
        errors = checker.check(self.root)['errors']
        self.assertTrue(any('privacy-review digest' in error for error in errors))
        self.assertTrue(any('trailing PNG' in error for error in errors))

    def test_screenshot_metadata_is_rejected_even_with_a_matching_digest(self):
        self.screenshot_fixture(metadata=True)
        self.assertTrue(any('unreviewed PNG metadata' in error for error in checker.check(self.root)['errors']))

    def test_screenshot_approval_does_not_allow_other_media_paths(self):
        path = self.screenshot_fixture()
        path.rename(self.root / 'unreviewed.png')
        self.assertTrue(any('unapproved media' in error for error in checker.check(self.root)['errors']))

    def test_jpeg_screenshot_metadata_rejection_includes_reviewed_bytes(self):
        # Marker-only fixtures exercise metadata review, not an image decoder.
        def segment(marker, payload):
            return b'\xff' + bytes([marker]) + struct.pack('>H', len(payload) + 2) + payload
        header = b'\xff\xd8' + segment(0xe0, b'JFIF\0\x01\x01\0\0\x01\0\x01\0\0')
        scan = segment(0xda, b'\x01\x01\0\0\x3f\0') + b'\xff\xd9'
        path = self.root / 'docs/images/screenshots/example.jpg'
        path.parent.mkdir(parents=True)
        approval = self.root / 'tools/approved-artwork.json'
        approval.parent.mkdir()
        for marker, payload in ((0xe1, b'Exif\0\0synthetic account'),
                                (0xed, b'Photoshop 3.0\0synthetic account'),
                                (0xfe, b'synthetic private comment')):
            with self.subTest(marker=marker):
                data = header + segment(marker, payload) + scan
                path.write_bytes(data)
                approval.write_text(json.dumps({'readme_screenshots': {
                    'docs/images/screenshots/example.jpg': hashlib.sha256(data).hexdigest()}}))
                self.assertTrue(any('unreviewed JPEG metadata' in error for error in checker.check(self.root)['errors']))
        data = header + scan
        path.write_bytes(data)
        approval.write_text(json.dumps({'readme_screenshots': {
            'docs/images/screenshots/example.jpg': hashlib.sha256(data).hexdigest()}}))
        self.assertEqual(checker.check(self.root)['errors'], [])
        self.assertTrue(checker.jpeg_metadata_errors(data[:-1]))

    def test_only_verified_upstream_source_archive_is_accepted(self):
        name, expected = next(iter(checker.SOURCE_ARCHIVES.items()))
        archive = self.root / name
        archive.parent.mkdir(parents=True)
        original = Path(__file__).resolve().parent.parent / name
        shutil.copyfile(original, archive)
        self.assertEqual(hashlib.sha256(archive.read_bytes()).hexdigest(), expected)
        self.assertEqual(checker.check(self.root)['errors'], [])
        archive.write_bytes(archive.read_bytes() + b'corrupted')
        self.assertTrue(any('source archive checksum mismatch' in error for error in checker.check(self.root)['errors']))

    def test_missing_document_heading_is_rejected(self):
        (self.root / 'README.md').write_text('[guide](guide.md#absent)')
        (self.root / 'guide.md').write_text('# Guide')
        self.assertTrue(any('unavailable Markdown heading' in x for x in checker.check(self.root)['errors']))

    def test_unreviewed_binary_patch_media_is_rejected(self):
        p = self.root / 'changes/patches/winixexplorer-host.patch.xz'
        p.parent.mkdir(parents=True)
        p.write_bytes(lzma.compress(b'diff --git a/image.png b/image.png\nGIT binary patch\nliteral 1\nfixture\n'))
        self.assertTrue(any('binary patch media requires' in x for x in checker.check(self.root)['errors']))

    def test_profile_cleanup_preserves_live_mount_contents(self):
        profile = audit_runner.DisposableProfile()
        with mock.patch.object(audit_runner, 'mounted_paths', return_value=[Path('/synthetic/mount')]):
            with self.assertRaises(RuntimeError):
                with profile as temporary:
                    marker = Path(temporary) / 'keep.txt'
                    marker.write_text('preserve synthetic fixture')
        self.addCleanup(shutil.rmtree, profile.path, True)
        self.assertEqual(marker.read_text(), 'preserve synthetic fixture')

    def test_download_refuses_truncation_and_leaves_no_cache_file(self):
        good = b'verified synthetic source bytes'
        response = mock.MagicMock()
        response.__enter__.return_value = response
        response.url = 'https://example.invalid/source'
        response.headers = {'Content-Length': str(len(good))}
        response.read.return_value = good[:-3]
        target = self.root / 'source.tar.xz'
        with mock.patch.object(reconstruction.urllib.request, 'urlopen', return_value=response):
            with self.assertRaises(RuntimeError):
                reconstruction.download_input(response.url, target, hashlib.sha256(good).hexdigest(), attempts=1)
        self.assertFalse(target.exists())
        self.assertEqual(list(self.root.iterdir()), [])

    def test_download_publishes_verified_bytes_and_never_overwrites_cache(self):
        good = b'verified synthetic source bytes'
        response = mock.MagicMock()
        response.__enter__.return_value = response
        response.url = 'https://example.invalid/source'
        response.headers = {'Content-Length': str(len(good))}
        response.read.return_value = good
        target = self.root / 'source.tar.xz'
        with mock.patch.object(reconstruction.urllib.request, 'urlopen', return_value=response):
            reconstruction.download_input(response.url, target, hashlib.sha256(good).hexdigest(), attempts=1)
            self.assertEqual(target.read_bytes(), good)
            with self.assertRaises(RuntimeError):
                reconstruction.download_input(response.url, target, hashlib.sha256(good).hexdigest(), attempts=1)
        self.assertEqual(target.read_bytes(), good)

    def test_helper_plan_stages_only_named_helpers_and_rejects_tampering(self):
        build = self.root / 'build'
        build.mkdir()
        shutil.copy2('/usr/bin/true', build / 'winixexplorer-tcrypt')
        plan = self.root / 'plan.json'
        tool = ROOT / 'tools/install-system-helpers.py'
        subprocess.run([sys.executable, str(tool), '--plan', str(plan), '--build-dir', str(build)], check=True, capture_output=True)
        staged = self.root / 'stage'
        subprocess.run([sys.executable, str(tool), '--apply', str(plan), '--destdir', str(staged)], check=True, capture_output=True)
        self.assertEqual((staged / 'usr/libexec/winixexplorer-tcrypt').read_bytes(), (build / 'winixexplorer-tcrypt').read_bytes())
        self.assertEqual((staged / 'usr/libexec/winixexplorer-tcrypt').stat().st_mode & 0o777, 0o755)
        (build / 'winixexplorer-tcrypt').write_bytes(b'changed after approval')
        result = subprocess.run([sys.executable, str(tool), '--apply', str(plan), '--destdir', str(self.root / 'tampered')], capture_output=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertFalse((self.root / 'tampered').exists())

    def test_helper_rejects_symlink_target_without_touching_target(self):
        build = self.root / 'build'
        build.mkdir()
        shutil.copy2('/usr/bin/true', build / 'winixexplorer-tcrypt')
        plan = self.root / 'plan.json'
        tool = ROOT / 'tools/install-system-helpers.py'
        subprocess.run([sys.executable, str(tool), '--plan', str(plan), '--build-dir', str(build)], check=True, capture_output=True)
        staged = self.root / 'stage/usr/libexec'
        staged.mkdir(parents=True)
        outside = self.root / 'unrelated'
        outside.write_bytes(b'keep me')
        (staged / 'winixexplorer-tcrypt').symlink_to(outside)
        result = subprocess.run([sys.executable, str(tool), '--apply', str(plan), '--destdir', str(self.root / 'stage')], capture_output=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(outside.read_bytes(), b'keep me')
        self.assertFalse((staged / 'winixexplorer-network-mount').exists())

if __name__ == '__main__': unittest.main()
