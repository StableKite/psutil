"""Offline release failure controls; no credentials or production HTTP requests."""

import base64
import csv
import hashlib
import importlib.util
import io
import json
import os
import subprocess
import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest.mock import patch

spec = importlib.util.spec_from_file_location(
    'psutil_release', Path(__file__).with_name('release.py')
)
release = importlib.util.module_from_spec(spec)
spec.loader.exec_module(release)
carrier_spec = importlib.util.spec_from_file_location(
    'psutil_evidence_carrier', Path(__file__).with_name('prepare_evidence.py')
)
carrier = importlib.util.module_from_spec(carrier_spec)
carrier_spec.loader.exec_module(carrier)
libraries_spec = importlib.util.spec_from_file_location(
    'psutil_wheel_libraries',
    Path(__file__).with_name('copy_wheel_support_libs.py'),
)
libraries = importlib.util.module_from_spec(libraries_spec)
libraries_spec.loader.exec_module(libraries)
snapshot_spec = importlib.util.spec_from_file_location(
    'psutil_source_snapshot', Path(__file__).with_name('source_snapshot.py')
)
snapshot = importlib.util.module_from_spec(snapshot_spec)
snapshot_spec.loader.exec_module(snapshot)
audit_spec = importlib.util.spec_from_file_location(
    'psutil_wheel_audit', Path(__file__).with_name('audit_wheel.py')
)
audit = importlib.util.module_from_spec(audit_spec)
audit_spec.loader.exec_module(audit)


class Reply:
    def __init__(
        self, status=200, data=None, content='application/json', headers=None
    ):
        self.status_code = status
        self.headers = {'Content-Type': content, **(headers or {})}
        self.data = data

    def json(self):
        return self.data


class Session:
    def __init__(self, reply):
        self.reply = reply
        self.calls = []

    def get(self, *args, **kwargs):
        self.calls.append((args, kwargs))
        return self.reply


class ReleaseControls(unittest.TestCase):
    def test_snapshot_excludes_untracked_output_inside_checkout(self):
        # A local index fixture needs no injected authentication/configuration.
        # Keep this child environment private; the real task Git settings stay.
        fixture_env = {
            name: value
            for name, value in os.environ.items()
            if not name.startswith('GIT_CONFIG_')
            and name not in {'GIT_DIR', 'GIT_WORK_TREE', 'GIT_INDEX_FILE'}
        }
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            origin = root / 'checkout'
            subprocess.run(
                ['git', 'init', '-q', str(origin)], check=True, env=fixture_env
            )
            (origin / 'tracked.txt').write_bytes(b'owned tracked source')
            subprocess.run(
                ['git', '-C', str(origin), 'add', 'tracked.txt'],
                check=True,
                env=fixture_env,
            )
            output = origin / 'evidence/acceptance'
            output.mkdir(parents=True)
            (output / 'untracked-result.txt').write_bytes(
                b'never source input'
            )
            destination = output / 'source'
            self.assertEqual(
                snapshot.snapshot(origin, destination, env=fixture_env),
                ['tracked.txt'],
            )
            self.assertEqual(
                (destination / 'tracked.txt').read_bytes(),
                b'owned tracked source',
            )
            self.assertEqual(
                list(destination.iterdir()), [destination / 'tracked.txt']
            )

    def test_wheel_directories_are_not_record_payload_files(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            installed = root / 'installed'
            files = {
                'psutil/format_fixture.py': (
                    b'format control, not a native acceptance wheel'
                ),
                'psutil-0.dist-info/METADATA': b'Name: psutil\nVersion: 0\n',
            }
            record = 'psutil-0.dist-info/RECORD'
            table = io.StringIO()
            writer = csv.writer(table)
            for name, data in files.items():
                path = installed / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)
                writer.writerow([
                    name,
                    'sha256='
                    + base64.urlsafe_b64encode(hashlib.sha256(data).digest())
                    .rstrip(b'=')
                    .decode(),
                    len(data),
                ])
            writer.writerow([record, '', ''])
            wheel = root / 'record-format-control.whl'
            with zipfile.ZipFile(wheel, 'x') as archive:
                archive.writestr('psutil/', b'')
                archive.writestr('psutil-0.dist-info/', b'')
                for name, data in files.items():
                    archive.writestr(name, data)
                archive.writestr(record, table.getvalue())

            class Distribution:
                def locate_file(self, name):
                    return installed / name

            with patch.object(
                audit.importlib.metadata,
                'distribution',
                return_value=Distribution(),
            ):
                result = audit.audit(wheel)
            self.assertEqual(set(result['files']), set(files))

    def test_new_maintenance_branch_is_validation_only(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / 'source'
            (source / 'psutil').mkdir(parents=True)
            (source / 'pyproject.toml').write_text(
                '[project]\nname="psutil"\nversion="7.2.3"\n'
            )
            (source / 'psutil/__init__.py').write_text(
                '__version__ = "7.2.3"\n'
            )
            event = root / 'event.json'
            event.write_text(
                json.dumps({
                    'repository': {
                        'full_name': 'StableKite/psutil',
                        'default_branch': 'master',
                    },
                    'before': '0' * 40,
                })
            )
            output = root / 'publication'
            output.mkdir()
            head = '1' * 40
            environment = {
                'GITHUB_EVENT_PATH': str(event),
                'GITHUB_EVENT_NAME': 'push',
                'GITHUB_REF': 'refs/heads/stablekite/7.2.2-interpreters',
                'GITHUB_REPOSITORY': 'StableKite/psutil',
                'GITHUB_SHA': head,
                'GITHUB_OUTPUT': str(root / 'outputs'),
            }
            with patch.dict(os.environ, environment, clear=True), patch.object(
                release, 'git', return_value=head
            ), patch.object(
                release,
                'runtime_policy',
                return_value={'unit_test_fixture': True},
            ):
                release.plan_release(source, output)
            self.assertFalse(
                release.read(output / 'PLAN.json')['should_publish']
            )
            self.assertIsNone(
                release.read(output / 'PLAN.json')['previous_version']
            )

    def test_new_default_branch_cannot_guess_a_previous_version(self):
        with self.assertRaisesRegex(ValueError, 'real previous commit'):
            release.previous_version(Path('.'), '0' * 40)

    def test_unchanged_push_skips_publication(self):
        self.assertEqual(
            release.release_decision(
                'push', 'refs/heads/master', 'master', '1.2', '1.2'
            ),
            (False, 'unchanged-version'),
        )

    def test_changed_default_push_publishes(self):
        self.assertEqual(
            release.release_decision(
                'push', 'refs/heads/master', 'master', '1.2', '1.3'
            ),
            (True, 'version-change'),
        )

    def test_feature_and_pull_request_never_publish(self):
        for event, ref in [
            ('push', 'refs/heads/feature'),
            ('pull_request', 'refs/pull/1/merge'),
            ('workflow_dispatch', 'refs/heads/feature'),
            ('push', 'refs/heads/Master'),
        ]:
            with self.subTest(event=event, ref=ref):
                self.assertFalse(
                    release.release_decision(
                        event, ref, 'master', '1.2', '1.3'
                    )[0]
                )

    def test_manual_default_publish_is_explicit(self):
        self.assertTrue(
            release.release_decision(
                'workflow_dispatch', 'refs/heads/master', 'master', None, '1.2'
            )[0]
        )

    def test_all_publication_phases_refuse_validation_only(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            release.write(root / 'PLAN.json', {'should_publish': False})
            for function, extra in [
                (release.collision_release, ()),
                (release.validate_release, (root,)),
                (release.upload_release, ()),
                (release.confirm_release, ()),
            ]:
                with self.subTest(
                    phase=function.__name__
                ), self.assertRaisesRegex(
                    ValueError, 'forbidden for validation-only'
                ):
                    function(root, root, *extra)
            self.assertEqual(
                {path.name for path in root.iterdir()}, {'PLAN.json'}
            )

    def test_collision_checks_semantic_order_including_local_versions(self):
        release.check_collision(['1.9', '1.10rc1'], '1.10')
        for versions, candidate in [
            (['1.10'], '1.10'),
            (['1.11'], '1.10'),
            (['1.10+other'], '1.10'),
            (['1.10.post1'], '1.10'),
        ]:
            with self.subTest(versions=versions), self.assertRaises(
                ValueError
            ):
                release.check_collision(versions, candidate)

    def test_invalid_server_version_is_not_treated_as_absent(self):
        with self.assertRaises(ValueError):
            release.check_collision(['not-a-version'], '1.10')

    def test_read_phases_reject_write_token_even_with_read_credential(self):
        with patch.dict(
            os.environ,
            {
                'DEVPI_TOKEN': 'offline-placeholder',
                'DEVPI_READ_TOKEN': 'offline-placeholder',
            },
            clear=True,
        ):
            with self.assertRaisesRegex(ValueError, 'Write-only'):
                release.read_session()

    def test_missing_read_credential_fails_closed(self):
        with patch.dict(os.environ, {}, clear=True), self.assertRaisesRegex(
            ValueError, 'separately authorized'
        ):
            release.read_session()

    def test_read_session_tls_and_credential_separation(self):
        with patch.dict(
            os.environ, {'DEVPI_READ_TOKEN': 'offline-placeholder'}, clear=True
        ):
            with release.read_session() as session:
                self.assertIs(session.verify, True)
                self.assertFalse(session.trust_env)
                self.assertEqual(session.auth, ('', 'offline-placeholder'))

    def test_only_canonical_https_urls_are_accepted(self):
        self.assertEqual(
            release.safe_url(release.INDEX + '+api'), release.INDEX + '+api'
        )
        for url in [
            'http://devpi.stablekite.com/StableKite/index/+api',
            'https://devpi.stablekite.com:4438/StableKite/index/+api',
            'https://other.example/StableKite/index/+api',
            'https://devpi.stablekite.com/StableKite/index/../other',
            'https://devpi.stablekite.com/StableKite/index/%2e%2e/other',
            'https://devpi.stablekite.com/StableKite/index/file?redirect=other',
        ]:
            with self.subTest(url=url), self.assertRaises(ValueError):
                release.safe_url(url)

    def test_redirect_auth_html_and_invalid_schema_fail_closed(self):
        for reply in [
            Reply(302),
            Reply(401),
            Reply(403),
            Reply(500),
            Reply(content='text/html'),
            Reply(data={'type': 'different', 'result': {}}),
        ]:
            session = Session(reply)
            with self.subTest(status=reply.status_code), self.assertRaises(
                ValueError
            ):
                release.get_json(session, release.INDEX + '+api', 'apiconfig')
            self.assertIs(session.calls[0][1]['allow_redirects'], False)
            self.assertEqual(session.calls[0][1]['timeout'], (10, 30))

    def test_only_api_verified_404_means_project_absent(self):
        with self.assertRaises(ValueError):
            release.get_json(
                Session(Reply(404)),
                release.INDEX + 'psutil',
                'projectconfig',
                True,
            )
        self.assertEqual(
            release.get_json(
                Session(Reply(404, headers={'X-DEVPI-API-VERSION': '2'})),
                release.INDEX + 'psutil',
                'projectconfig',
                True,
            ),
            {},
        )

    def test_authentication_must_confirm_identity_and_exact_index(self):
        for result in [
            {'authstatus': ['noauth', '', []], 'index': release.INDEX},
            {
                'authstatus': ['ok', 'owner', []],
                'index': 'https://other.example/index/',
            },
        ]:
            with self.subTest(result=result), self.assertRaises(ValueError):
                release.authenticate(
                    Session(
                        Reply(data={'type': 'apiconfig', 'result': result})
                    )
                )
        release.authenticate(
            Session(
                Reply(
                    data={
                        'type': 'apiconfig',
                        'result': {
                            'authstatus': ['ok', 'owner', []],
                            'index': release.INDEX.rstrip('/'),
                        },
                    }
                )
            )
        )

    def test_cross_platform_manifest_paths_and_escape_rejection(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / 'distributions').mkdir()
            path = root / 'distributions/a.whl'
            path.write_bytes(b'not interpreted as a wheel')
            self.assertEqual(
                release.safe_file(root, 'distributions\\a.whl'), path.resolve()
            )
            for relative in [
                '../a.whl',
                'C:/a.whl',
                '/a.whl',
                'distributions/../../a.whl',
            ]:
                with self.subTest(relative=relative), self.assertRaises(
                    ValueError
                ):
                    release.safe_file(root, relative)

    def test_missing_musl_targets_cannot_form_a_publish_set(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            for target in release.TARGETS[:3]:
                (root / ('acceptance-' + target)).mkdir()
            with self.assertRaisesRegex(ValueError, 'All five exact'):
                release.collect_artifacts(root, {})

    def test_version_mismatch_is_rejected(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / 'psutil').mkdir(parents=True)
            (root / 'pyproject.toml').write_text(
                '[project]\nname="psutil"\nversion="1.2"\n'
            )
            (root / 'psutil/__init__.py').write_text('__version__ = "1.3"\n')
            with self.assertRaisesRegex(ValueError, 'versions differ'):
                release.source_version(root)

    def test_evidence_preserves_failed_receipts_and_original_bytes(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source, destination = root / 'original', root / 'carrier'
            source.mkdir()
            (source / 'RECEIPT.json').write_text(
                '{"status":"FAILED","exit_code":1}\n'
            )
            (source / 'native.whl').write_bytes(bytes(range(256)))
            (source / 'qualified-release/consumer/bin').mkdir(parents=True)
            (source / 'acceptance/consumer/lib').mkdir(parents=True)
            (source / 'acceptance/consumer/lib/native.so').write_bytes(
                b'reproducible musl consumer, not original wheel evidence'
            )
            if os.name == 'posix':
                (source / 'qualified-release/consumer/bin/python').symlink_to(
                    '/this-container-only-sdk-does-not-exist/python'
                )
                (source / 'foreign-link').symlink_to(root / 'outside-original')
            else:
                (source / 'qualified-release/consumer/bin/python').write_bytes(
                    b'excluded environment'
                )
            before = {
                name: release.sha(source / name)
                for name in ('RECEIPT.json', 'native.whl')
            }
            manifest = carrier.prepare(source, destination)
            self.assertEqual(
                {name: release.sha(source / name) for name in before}, before
            )
            self.assertEqual(
                {name: release.sha(destination / name) for name in before},
                before,
            )
            self.assertEqual(
                release.read(destination / 'RECEIPT.json')['status'], 'FAILED'
            )
            self.assertFalse(
                (destination / 'qualified-release/consumer').exists()
            )
            self.assertFalse((destination / 'acceptance/consumer').exists())
            self.assertEqual(set(manifest['files']), set(before))
            self.assertIn(
                'qualified-release/consumer',
                {item['path'] for item in manifest['excluded']},
            )
            self.assertIn(
                'acceptance/consumer',
                {item['path'] for item in manifest['excluded']},
            )
            if os.name == 'posix':
                self.assertFalse((destination / 'foreign-link').exists())
                self.assertIn(
                    'foreign-link',
                    {item['path'] for item in manifest['excluded']},
                )

    def test_evidence_carrier_refuses_recursive_or_existing_destinations(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / 'original'
            source.mkdir()
            for destination in (source, source / 'nested', root):
                with self.subTest(destination=destination), self.assertRaises(
                    ValueError
                ):
                    carrier.prepare(source, destination)
            existing = root / 'existing'
            existing.mkdir()
            with self.assertRaises(FileExistsError):
                carrier.prepare(source, existing)

    def test_wheel_support_libraries_keep_the_installed_relative_layout(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            installed, fixture = root / 'installed', root / 'fixture'
            installed.mkdir()
            fixture.mkdir()
            wheel = root / 'layout-control.whl'
            payload = b'layout fixture, not a native runtime acceptance wheel'
            (installed / 'psutil.libs').mkdir()
            (installed / 'psutil.libs/libexample-hash.so.6').write_bytes(
                payload
            )
            with zipfile.ZipFile(wheel, 'x') as archive:
                archive.writestr('psutil.libs/libexample-hash.so.6', payload)
                archive.writestr(
                    'psutil/original_test.py',
                    b'original source must remain unchanged',
                )
            result = libraries.copy_support_libraries(
                wheel, installed, fixture
            )
            self.assertEqual(set(result), {'psutil.libs/libexample-hash.so.6'})
            self.assertEqual(
                (fixture / 'psutil.libs/libexample-hash.so.6').read_bytes(),
                payload,
            )
            self.assertFalse((fixture / 'psutil/original_test.py').exists())

    def test_changed_or_escaping_support_library_is_rejected(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            installed, fixture = root / 'installed', root / 'fixture'
            (installed / 'psutil.libs').mkdir(parents=True)
            fixture.mkdir()
            (installed / 'psutil.libs/libexample.so').write_bytes(
                b'changed after installation'
            )
            for name in (
                'psutil.libs/libexample.so',
                'psutil.libs/../outside.so',
            ):
                wheel = root / (
                    'changed.whl' if '..' not in name else 'escaping.whl'
                )
                with zipfile.ZipFile(wheel, 'x') as archive:
                    archive.writestr(name, b'original wheel bytes')
                with self.subTest(name=name), self.assertRaises(ValueError):
                    libraries.copy_support_libraries(wheel, installed, fixture)
            self.assertEqual(list(fixture.iterdir()), [])


if __name__ == '__main__':
    unittest.main(verbosity=2)
