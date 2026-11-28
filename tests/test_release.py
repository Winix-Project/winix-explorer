# SPDX-License-Identifier: GPL-3.0-or-later
"""Release gates, checkpoints, identity and disposable-filesystem regressions."""
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
from release_checks import case_skips, inspect_package, legacy_package_fixture, matrix, preserved, qt_results
from release_config import METAINFO, debian_description, digest, identity, maintainer_parameters, policy, product_metadata, write_json
from release_environment import Capsule, extract_base

spec = importlib.util.spec_from_file_location('release_workflow', ROOT / 'tools/release.py')
workflow = importlib.util.module_from_spec(spec)
spec.loader.exec_module(workflow)


class ReleaseTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix='winix-release-test-')
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        self.release = {'version': '0.2.7', 'date': '2026-11-25', 'type': 'stable'}

    def metadata(self, version='0.2.7', date='2026-11-25'):
        path = self.root / METAINFO
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text('<component><releases><release version="' + version + '" date="' + date
                        + '" type="stable"/></releases></component>')
        return path

    def journal(self, resume=False):
        return workflow.Journal(self.root, {'source.cpp': 'frozen'}, self.release, 'desktop', resume)

    def test_shared_identity_accepts_current_metadata(self):
        self.metadata()
        self.assertEqual(identity(self.root), self.release)

    def cache_fixture(self):
        parent, target = self.root / 'parent', self.root / 'new-run'
        target.mkdir()
        for name in ('build-rootfs', 'build', 'host'):
            (parent / name).mkdir(parents=True)
        write_json(parent / 'build-rootfs/.winix-release-environment.json', {'base_sha256': 'a' * 64})
        (parent / 'build/object.o').write_bytes(b'cached object')
        (parent / 'host/source.cpp').write_text('unchanged source')
        inputs = {name: 'recipe-digest' for name in workflow.CACHE_RECIPES}
        write_json(parent / 'state.json', {'identity': self.release, 'inputs': inputs,
                   'steps': {'build': {'status': 'passed'}, 'base': {'result': {'sha256': 'a' * 64}}}})
        return parent, target, inputs

    def test_build_cache_is_an_independent_copy_without_approval_or_runtime_state(self):
        parent, target, inputs = self.cache_fixture()
        (parent / 'runtime-rootfs').mkdir()
        (parent / 'runtime-rootfs/private-preference').write_text('do not reuse')
        (parent / 'build/nested').mkdir()
        (parent / 'build/nested/runtime-test.moc').write_text('required generated Qt source')
        (parent / 'build/runtime-old-stage').mkdir()
        (parent / 'build/runtime-old-stage/scratch').write_text('do not reuse')
        result = workflow.seed_build_cache(parent, target, inputs, 'a' * 64)
        self.assertFalse(result['test_or_approval_results_reused'])
        self.assertFalse((target / 'state.json').exists())
        self.assertFalse((target / 'runtime-rootfs').exists())
        self.assertEqual((target / 'build/nested/runtime-test.moc').read_text(), 'required generated Qt source')
        self.assertFalse((target / 'build/runtime-old-stage').exists())
        self.assertEqual((target / 'host/source.cpp').stat().st_mtime_ns, (parent / 'host/source.cpp').stat().st_mtime_ns)
        (target / 'build/object.o').write_bytes(b'rebuilt object')
        self.assertEqual((parent / 'build/object.o').read_bytes(), b'cached object')

    def test_build_cache_rejects_incompatible_recipes_or_base_before_copying(self):
        parent, target, inputs = self.cache_fixture()
        for values, base in ((inputs, 'b' * 64), ({**inputs, workflow.CACHE_RECIPES[0]: 'different'}, 'a' * 64)):
            with self.assertRaisesRegex(ValueError, 'incompatible'):
                workflow.seed_build_cache(parent, target, values, base)
            self.assertEqual(list(target.iterdir()), [])

    def test_product_description_survives_debian_control_wrapping(self):
        metadata = product_metadata()
        value = debian_description(metadata)
        summary, body = value.split('\n', 1)
        self.assertEqual(summary, metadata['summary'])
        paragraphs = [' '.join(line.strip() for line in item.splitlines()) for item in body.strip().split('\n .\n')]
        self.assertEqual(paragraphs, metadata['description'])
        self.assertNotIn('Winix Copy', value)
        with mock.patch.dict('os.environ', {}, clear=True):
            self.assertEqual(maintainer_parameters()['DEBFULLNAME'], metadata['developer'])

    def test_missing_or_injected_product_metadata_is_rejected(self):
        metadata = self.root / METAINFO
        metadata.parent.mkdir(parents=True)
        original = (ROOT / METAINFO).read_text()
        for changed in (original.replace('<name>JokanderX</name>', '<name>JokanderX\nDepends: injected</name>'),
                        original.replace('<project_license>GPL-3.0-or-later</project_license>', ''),
                        original.replace('<pkgname>winix-explorer</pkgname>', ''),
                        original.replace('<pkgname>winix-explorer</pkgname>', '<pkgname>Bad Package/Name</pkgname>')):
            metadata.write_text(changed)
            with self.assertRaises(ValueError):
                product_metadata(self.root)

    def test_legacy_fixture_contains_shared_and_legacy_only_files(self):
        package = legacy_package_fixture(self.root / 'legacy.deb')
        self.assertEqual(subprocess.check_output(['dpkg-deb', '-f', str(package), 'Package'], text=True).strip(), 'winixexplorer')
        listing = subprocess.check_output(['dpkg-deb', '-c', str(package)], text=True)
        for name in ('usr/bin/winixexplorer', 'usr/share/applications/org.winix.Explorer.desktop', 'legacy-rename-fixture'):
            self.assertIn(name, listing)

    def test_invalid_versions_and_dates_are_rejected(self):
        for version, date in (('0.2', '2026-11-25'), ('01.2.3', '2026-11-25'), ('../../escape', '2026-11-25'),
                              ('0.2.7', '2026-02-30'), ('0.2.7', '20261125')):
            with self.subTest(version=version, date=date):
                self.metadata(version, date)
                with self.assertRaises(ValueError):
                    identity(self.root)

    def test_cmake_and_python_read_the_same_future_version(self):
        self.metadata('3.14.25')
        target = self.root / 'packaging/debian'
        target.mkdir(parents=True)
        shutil.copy2(self.root / METAINFO, target / 'org.winix.Explorer.metainfo.xml')
        script = self.root / 'version.cmake'
        script.write_text('set(CMAKE_SOURCE_DIR "' + str(self.root) + '")\n'
                          'include("' + str(ROOT / 'changes/additions/packaging/debian/release.cmake') + '")\n'
                          'file(WRITE "' + str(self.root / 'version.txt') + '" "${WINIXEXPLORER_RELEASE_VERSION}")\n')
        subprocess.run(['cmake', '-P', str(script)], check=True, capture_output=True)
        self.assertEqual((self.root / 'version.txt').read_text(), identity(self.root)['version'])

    def test_builder_rejects_version_override_before_building(self):
        result = subprocess.run([sys.executable, '-B', str(ROOT / 'tools/build-debian-package.py'),
                                 '--version', '99.99.99'], capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('must match AppStream', result.stderr)

    def test_successful_steps_are_cached_and_failures_are_retried(self):
        journal = self.journal()
        output = self.root / 'artifact'
        calls = []

        def build():
            calls.append('build')
            output.write_text('verified')
            return {'package': 'fixture'}

        journal.run('build', build, outputs=(output,))
        with self.assertRaises(RuntimeError):
            journal.run('check', lambda: (_ for _ in ()).throw(RuntimeError('fixture failure')))
        resumed = self.journal(resume=True)
        resumed.run('build', build, outputs=(output,))
        resumed.run('check', lambda: calls.append('check'))
        self.assertEqual(calls, ['build', 'check'])
        self.assertEqual(resumed.data['steps']['check']['status'], 'passed')

    def test_changed_checkpoint_output_is_rejected(self):
        journal = self.journal()
        output = self.root / 'artifact'
        journal.run('build', lambda: output.write_text('original'), outputs=(output,))
        output.write_text('changed')
        with self.assertRaisesRegex(ValueError, 'Checkpoint output changed'):
            self.journal(resume=True).run('build', lambda: self.fail('must not silently rebuild'), outputs=(output,))

    def test_resume_rejects_changed_source_or_profile(self):
        self.journal()
        for source, profile in (({'source.cpp': 'changed'}, 'desktop'), ({'source.cpp': 'frozen'}, 'ci')):
            with self.assertRaisesRegex(ValueError, 'changed'):
                workflow.Journal(self.root, source, self.release, profile, True)

    def test_explicit_refresh_discards_checks_and_always_resets_runtime(self):
        inputs = {'source.cpp': 'old', 'tools/release_environment.py': 'same', 'tools/debian-build-dependencies.txt': 'same',
                  'tools/bootstrap-rust.py': 'same', 'tools/rust-toolchain.json': 'same'}
        (self.root / 'source/tools').mkdir(parents=True)
        shutil.copy2(ROOT / 'tools/release-policy.json', self.root / 'source/tools/release-policy.json')
        journal = workflow.Journal(self.root, inputs, self.release, 'desktop', False)
        for name in ('base', 'build-environment', 'runtime-environment', 'rust', 'build', 'matrix'):
            journal.run(name, lambda: None)
        inputs['source.cpp'] = 'new'
        updated = workflow.Journal(self.root, inputs, self.release, 'desktop', True, refresh=True)
        self.assertEqual(set(updated.data['steps']), {'base', 'build-environment', 'rust'})
        self.assertTrue(list((self.root / 'history').glob('*/state.json')))

    def test_refresh_cannot_change_an_approved_bundle(self):
        journal = self.journal()
        journal.data['output'] = str(self.root / 'approved')
        journal.save()
        with self.assertRaisesRegex(ValueError, 'cannot be refreshed'):
            workflow.Journal(self.root, {'source.cpp': 'new'}, self.release, 'desktop', True, refresh=True)

    def test_source_refresh_of_a_cached_run_keeps_provenance_without_reimporting(self):
        inputs = {name: 'same' for name in workflow.CACHE_RECIPES}
        (self.root / 'source/tools').mkdir(parents=True)
        shutil.copy2(ROOT / 'tools/release-policy.json', self.root / 'source/tools/release-policy.json')
        journal = workflow.Journal(self.root, {**inputs, 'source.cpp': 'old'}, self.release, 'desktop', False)
        journal.data['build_cache_from'] = str(self.root / 'parent')
        for name in ('base', 'build-cache', 'build-environment', 'runtime-environment', 'build', 'matrix'):
            journal.run(name, lambda: None)
        updated = workflow.Journal(self.root, {**inputs, 'source.cpp': 'new'}, self.release, 'desktop', True, refresh=True)
        self.assertEqual(set(updated.data['steps']), {'base', 'build-cache', 'build-environment'})
        self.assertIn('build_cache_from', updated.data)
        updated = workflow.Journal(self.root, {**inputs, workflow.CACHE_RECIPES[0]: 'changed'}, self.release, 'desktop', True, refresh=True)
        self.assertNotIn('build_cache_from', updated.data)
        self.assertNotIn('build-cache', updated.data['steps'])

    def test_reconstruction_sync_preserves_only_unchanged_file_mtimes(self):
        fresh, target = self.root / 'fresh', self.root / 'host'
        fresh.mkdir(); target.mkdir()
        (fresh / 'same.cpp').write_text('same')
        (target / 'same.cpp').write_text('same')
        before = (target / 'same.cpp').stat().st_mtime_ns
        (fresh / 'changed.cpp').write_text('new')
        (target / 'changed.cpp').write_text('old')
        (target / 'removed.cpp').write_text('remove')
        workflow.synchronize_host(fresh, target)
        self.assertEqual((target / 'same.cpp').stat().st_mtime_ns, before)
        self.assertEqual((target / 'changed.cpp').read_text(), 'new')
        self.assertFalse((target / 'removed.cpp').exists())

    def test_maintainer_metadata_is_recovered_and_validated(self):
        previous = {'DEBFULLNAME': 'Fixture Maintainer', 'DEBEMAIL': 'fixture@example.invalid'}
        with mock.patch.dict('os.environ', {}, clear=True):
            self.assertEqual(workflow.maintainer_parameters(previous), previous)
        with mock.patch.dict('os.environ', {'DEBEMAIL': 'bad\nDepends: injected'}, clear=True):
            with self.assertRaises(ValueError):
                workflow.maintainer_parameters(previous)

    def test_failed_or_skipped_required_check_blocks_promotion(self):
        output = self.root / 'release'
        for status in ('failed', 'skipped', 'running'):
            with self.subTest(status=status), self.assertRaisesRegex(ValueError, 'incomplete required checks'):
                workflow.require_steps({'build': {'status': 'passed'}, 'check': {'status': status}}, ['build', 'check'])
                workflow.publish_bundle(self.root / 'candidate', output)
            self.assertFalse(output.exists())

    def test_failure_report_is_available_before_any_bundle(self):
        journal = self.journal()
        with self.assertRaises(RuntimeError):
            journal.run('fixture', lambda: (_ for _ in ()).throw(RuntimeError('expected fixture error')))
        report = json.loads((self.root / 'report.json').read_text())
        self.assertEqual(report['status'], 'failed')
        self.assertFalse(report['ready_for_release'])
        self.assertIn('expected fixture error', report['checks']['fixture']['error'])

    def test_existing_output_is_never_replaced(self):
        candidate = self.root / 'candidate'
        candidate.mkdir()
        (candidate / 'package.deb').write_bytes(b'new package')
        output = self.root / 'release'
        output.mkdir()
        (output / 'package.deb').write_bytes(b'official package')
        with self.assertRaisesRegex(ValueError, 'existing output'):
            workflow.publish_bundle(candidate, output)
        self.assertEqual((output / 'package.deb').read_bytes(), b'official package')

    def test_completed_bundle_is_copied_with_exact_bytes(self):
        candidate = self.root / 'candidate'
        candidate.mkdir()
        (candidate / 'package.deb').write_bytes(b'fixture package')
        workflow.publish_bundle(candidate, self.root / 'release')
        self.assertEqual(digest(candidate / 'package.deb'), digest(self.root / 'release/package.deb'))

    def test_completed_bundle_verification_covers_metadata_and_extra_files(self):
        output = self.root / 'bundle'
        output.mkdir()
        (output / 'manifest.json').write_text('{"verified":true}')
        expected = {'manifest.json': digest(output / 'manifest.json')}
        workflow.verify_bundle(output, expected)
        (output / 'extra.txt').write_text('unexpected')
        with self.assertRaisesRegex(ValueError, 'file list changed'):
            workflow.verify_bundle(output, expected)
        (output / 'extra.txt').unlink()
        (output / 'manifest.json').write_text('{"verified":false}')
        with self.assertRaisesRegex(ValueError, 'bundle changed'):
            workflow.verify_bundle(output, expected)

    def test_cached_base_detects_tampering(self):
        archive = self.root / 'base.tar'
        archive.write_bytes(b'fixture archive bytes')
        cached, expected = workflow.remember_base(archive, digest(archive), self.root / 'cache')
        self.assertEqual(workflow.cached_base(self.root / 'cache'), (cached, expected))
        cached.write_bytes(b'altered base')
        with self.assertRaisesRegex(ValueError, 'checksum mismatch'):
            workflow.cached_base(self.root / 'cache')

    def test_resuming_cannot_silently_ignore_a_different_requested_base(self):
        data = {'steps': {'base': {'status': 'passed', 'result': {'sha256': 'a' * 64}}}}
        workflow.verify_base_request(data, None)
        workflow.verify_base_request(data, 'a' * 64)
        with self.assertRaisesRegex(ValueError, 'Base filesystem changed'):
            workflow.verify_base_request(data, 'b' * 64)

    def base_archive(self, entries):
        path = self.root / 'base.tar'
        with tarfile.open(path, 'w') as archive:
            for name, data, link in entries:
                member = tarfile.TarInfo(name)
                if link is not None:
                    member.type = tarfile.SYMTYPE
                    member.linkname = link
                    archive.addfile(member)
                else:
                    member.size = len(data)
                    archive.addfile(member, io.BytesIO(data))
        return path

    def test_base_checksum_is_checked_before_extraction(self):
        archive = self.base_archive([('etc/os-release', b'ID=debian\nVERSION_ID="13"\n', None)])
        with self.assertRaisesRegex(ValueError, 'checksum mismatch'):
            extract_base(archive, '0' * 64, self.root / 'rootfs')
        self.assertFalse((self.root / 'rootfs').exists())

    def test_absolute_chroot_symlinks_are_contained(self):
        archive = self.base_archive([('usr/lib/os-release', b'ID=debian\nVERSION_ID="13"\n', None),
                                     ('etc/os-release', b'', '/usr/lib/os-release')])
        destination = self.root / 'rootfs'
        extract_base(archive, digest(archive), destination)
        self.assertFalse((destination / 'etc/os-release').readlink().is_absolute())
        self.assertTrue((destination / '.winix-release-environment.json').is_file())

    def test_escaping_base_symlink_does_not_write_outside(self):
        archive = self.base_archive([('escape', b'', '../outside'), ('escape/keep.txt', b'overwrite', None)])
        outside = self.root / 'outside'
        outside.mkdir()
        (outside / 'keep.txt').write_bytes(b'original')
        with self.assertRaises((ValueError, tarfile.FilterError)):
            extract_base(archive, digest(archive), self.root / 'rootfs')
        self.assertEqual((outside / 'keep.txt').read_bytes(), b'original')

    def test_package_commands_require_a_managed_filesystem(self):
        with self.assertRaisesRegex(ValueError, 'managed disposable'):
            Capsule(Path('/'), self.root / 'source', self.root)

    def test_package_commands_are_wrapped_in_private_namespace(self):
        root = self.root / 'rootfs'
        root.mkdir()
        write_json(root / '.winix-release-environment.json', {'schema': 1})
        capsule = Capsule(root, self.root / 'source', self.root)
        command = capsule.command(['apt-get', 'purge', '-y', 'winixexplorer'], root_user=True)
        self.assertEqual(command[0], 'bwrap')
        self.assertIn('--unshare-user', command)
        self.assertIn('/release-fakeroot/fakeroot', command)
        self.assertEqual(command[-4:], ['apt-get', 'purge', '-y', 'winixexplorer'])
        self.assertIn(str(root), command)

    def test_missing_configured_suite_is_an_error(self):
        with mock.patch('release_checks.policy', return_value={'tests': {'host': ['required-test']}}), \
                mock.patch('release_checks.subprocess.check_output', return_value='{"tests":[]}'), \
                mock.patch('release_checks.subprocess.run') as run:
            with self.assertRaisesRegex(ValueError, 'not configured'):
                matrix(self.root, self.root / 'build', self.root / 'extracted', self.root / 'stage', self.root / 'output')
            run.assert_not_called()

    def test_required_qt_checks_cannot_skip_or_report_zero_tests(self):
        path = self.root / 'qt.log'
        for text in ('Totals: 0 passed, 0 failed, 0 skipped', 'Totals: 4 passed, 0 failed, 1 skipped',
                     'Totals: 3 passed, 1 failed, 0 skipped', 'process exited without a result'):
            path.write_text(text)
            with self.assertRaises(ValueError):
                qt_results(path)

    def test_only_named_case_skips_are_accepted(self):
        allowed = {'allowed_case_skips': {'host/fixture': ['Fixture::persistenceHelper()']}}
        text = 'SKIP   : Fixture::persistenceHelper() Subprocess only.\nTotals: 4 passed, 0 failed, 1 skipped\n'
        details = case_skips(text, 'host', 'fixture', allowed)
        self.assertEqual(details[0]['reason'], 'Subprocess only.')
        with self.assertRaisesRegex(ValueError, 'Unapproved case skip'):
            case_skips(text.replace('persistenceHelper', 'requiredFeature'), 'host', 'fixture', allowed)

    def test_unreported_or_python_skips_and_zero_tests_block_validation(self):
        for text in ('Totals: 2 passed, 0 failed, 1 skipped\n', 'Ran 4 tests\nOK (skipped=1)\n', 'Ran 0 tests\nOK\n'):
            with self.assertRaises(ValueError):
                case_skips(text, 'host', 'fixture', {})

    def test_archive_receipt_mismatch_prevents_extraction(self):
        package = self.root / 'fixture.deb'
        package.write_bytes(b'synthetic archive')
        write_json(package.with_name(package.name + '.json'), {'sha256': '0' * 64})
        with self.assertRaisesRegex(ValueError, 'checksums disagree'):
            inspect_package(package, self.root / 'extracted', self.root / 'control', self.release)
        self.assertFalse((self.root / 'extracted').exists())

    def test_removal_retains_only_the_named_conffile_with_either_path_spelling(self):
        root = self.root / 'runtime'
        conf = root / 'etc/apparmor.d/winix-preview-bwrap'
        conf.parent.mkdir(parents=True)
        conf.write_text('private sandbox policy')
        baseline = {'preferences': {}, 'dolphin': {}}
        relative = 'etc/apparmor.d/winix-preview-bwrap'
        for payload, allowed in ((relative, '/' + relative), ('/' + relative, relative)):
            with self.subTest(payload=payload, allowed=allowed):
                result = preserved(root, baseline, removed=True, file_names=[payload], retained_conffiles=[allowed])
                self.assertEqual(result['retained_conffiles'], [payload])
                with self.assertRaisesRegex(ValueError, 'Package removal left files'):
                    preserved(root, baseline, removed=True, file_names=[payload])
                other = root / 'etc/apparmor.d/unexpected-policy'
                other.write_text('must not be retained')
                with self.assertRaisesRegex(ValueError, 'unexpected-policy'):
                    preserved(root, baseline, removed=True,
                              file_names=[payload, 'etc/apparmor.d/unexpected-policy'], retained_conffiles=[allowed])
                other.unlink()
        conf.unlink()
        self.assertEqual(preserved(root, baseline, removed=True, file_names=[relative])['remaining_package_files'], 0)

    def test_removed_package_and_preferences_are_both_checked(self):
        root = self.root / 'runtime'
        (root / 'home/test').mkdir(parents=True)
        marker = root / 'home/test/preferences'
        marker.write_bytes(b'keep')
        baseline = {'preferences': {'home/test/preferences': digest(marker)}, 'dolphin': {}}
        leftovers = root / 'usr/bin/winixexplorer'
        leftovers.parent.mkdir(parents=True)
        leftovers.write_bytes(b'leftover')
        with self.assertRaisesRegex(ValueError, 'left files'):
            preserved(root, baseline, removed=True, file_names=['/usr/bin/winixexplorer'])
        leftovers.unlink()
        self.assertEqual(preserved(root, baseline, removed=True)['remaining_package_files'], 0)
        marker.write_bytes(b'changed')
        with self.assertRaisesRegex(ValueError, 'preserved fixture'):
            preserved(root, baseline)

    def test_shared_policy_contains_required_metadata_and_suites(self):
        current = policy()
        self.assertIn('packagekittransactiontest', current['tests']['host'])
        self.assertIn('startupactivationtest', current['tests']['host'])
        self.assertIn('defaultsettingstest', current['tests']['host'])


if __name__ == '__main__':
    unittest.main()
