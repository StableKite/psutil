"""Build and qualify one native stable free-threaded psutil source snapshot."""

import hashlib
import json
import os
import subprocess
import sys
import tomllib
import zipfile
from datetime import UTC
from datetime import datetime
from pathlib import Path

origin, out = [Path(value).resolve() for value in sys.argv[1:]]
out.mkdir(parents=True, exist_ok=False)
sys.path.insert(0, str(Path(__file__).resolve().parent))
import release
from source_snapshot import snapshot

source = out / 'source'
snapshot(origin, source)
tools = source / 'tools/acceptance'
head = subprocess.check_output(
    [
        'git',
        '-c',
        'safe.directory=' + str(origin),
        '-C',
        str(origin),
        'rev-parse',
        'HEAD',
    ],
    text=True,
).strip()
assert head == os.environ['GITHUB_SHA']
records = []
started = datetime.now(UTC).isoformat()


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


inputs = {
    p.relative_to(source).as_posix(): sha(p)
    for p in source.rglob('*')
    if p.is_file()
}
(out / 'SOURCE_SHA256.json').write_text(json.dumps(inputs, indent=2) + '\n')


def persist(status):
    (out / 'RECEIPT.json').write_text(
        json.dumps(
            {
                'status': status,
                'git_head': head,
                'started_utc': started,
                'updated_utc': datetime.now(UTC).isoformat(),
                'source_manifest_sha256': sha(out / 'SOURCE_SHA256.json'),
                'runtime': sys.version,
                'GIL': sys._is_gil_enabled(),
                'gil_flag': sys.flags.gil,
                'stages': records,
            },
            indent=2,
        )
        + '\n'
    )


def run(name, argv, limit=90, cwd=source, env_overrides=None):
    argv = list(map(str, argv))
    record = {
        'name': name,
        'argv': argv,
        'cwd': str(cwd),
        'timeout_seconds': limit,
    }
    records.append(record)
    environment = os.environ.copy()
    if env_overrides is not None:
        assert set(env_overrides) <= {
            'PSUTIL_ROOT_DIR',
            'PSUTIL_TESTING',
            'PYTHONPATH',
        }
        environment.update(env_overrides)
        record['environment_set_before_exec'] = env_overrides
    persist('RUNNING')
    print(json.dumps({'stage': name, 'status': 'STARTED'}), flush=True)
    try:
        with (out / (name + '.stdout.log')).open('xb') as stdout, (
            out / (name + '.stderr.log')
        ).open('xb') as stderr:
            result = subprocess.run(
                argv,
                cwd=cwd,
                stdout=stdout,
                stderr=stderr,
                timeout=limit,
                shell=False,
                check=False,
                env=environment,
            )
        record['exit_code'] = result.returncode
    except subprocess.TimeoutExpired:
        record.update(exit_code=None, timed_out=True)
        raise
    finally:
        record.update(
            stdout_sha256=sha(out / (name + '.stdout.log')),
            stderr_sha256=sha(out / (name + '.stderr.log')),
        )
        persist('RUNNING')
        print(json.dumps({'stage': name, **record}), flush=True)
    assert result.returncode == 0, (name, result.returncode)


try:
    runtime = release.runtime_policy()
    (out / 'RUNTIME.json').write_text(json.dumps(runtime, indent=2) + '\n')
    target = os.environ['STABLEKITE_TARGET']
    assert target in release.TARGETS
    version = tomllib.loads((source / 'pyproject.toml').read_text())[
        'project'
    ]['version']
    distributions = out / 'distributions'
    run(
        'original-source-build',
        [sys.executable, '-m', 'build', '--outdir', distributions],
        240,
    )
    (original,) = distributions.glob('*.whl')
    (sdist,) = distributions.glob('*.tar.gz')
    if os.name == 'nt':
        wheel = original
    else:
        repaired = out / 'repaired'
        run(
            'native-ABI-repair',
            [
                sys.executable,
                '-m',
                'auditwheel',
                'repair',
                original,
                '--wheel-dir',
                repaired,
            ],
            90,
        )
        (wheel,) = repaired.glob('*.whl')
    abi = 'cp' + ''.join(map(str, sys.version_info[:2]))
    release.check_wheel(wheel, version, target, abi)
    consumer = out / 'consumer'
    python = consumer / (
        'Scripts/python.exe' if os.name == 'nt' else 'bin/python'
    )
    run(
        'fresh-consumer',
        [sys.executable, '-I', '-B', '-m', 'venv', '--copies', consumer],
    )
    if os.name == 'nt':
        # Real source build of the SDK's pywin32 dependency, no postinstall.
        run(
            'original-pywin32-test-dependency',
            [
                python,
                '-m',
                'pip',
                'install',
                'git+https://github.com/StableKite/pywin32.git@df59f200af01a37de0b1b85312785756c32cbb0a',
            ],
            900,
        )
    run(
        'ordinary-pip-install',
        [
            python,
            '-m',
            'pip',
            'install',
            str(wheel) + '[test]',
            'greenlet==3.5.6',
        ],
        240,
    )
    run(
        'original-wheel-and-installed-RECORD',
        [python, '-I', '-B', tools / 'audit_wheel.py', wheel, out / 'record'],
    )
    # Upstream child tests prepend their own source root. Give that fixture
    # the exact qualified payload, including repaired support-library layout.
    with zipfile.ZipFile(wheel) as archive:
        for name in archive.namelist():
            if name.endswith('/'):
                continue
            if not name.startswith(('psutil/', 'psutil.libs/')):
                continue
            path = source / name
            assert path.resolve().is_relative_to(source)
            data = archive.read(name)
            if path.exists():
                assert path.read_bytes() == data, name
            else:
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)
    run(
        'all-original-tests-disposable-CI',
        [
            python,
            '-I',
            '-B',
            tools / 'run_original_suite.py',
            source,
            out / 'original-tests',
        ],
        1200,
        env_overrides={
            'PSUTIL_ROOT_DIR': str(source),
            'PSUTIL_TESTING': '1',
            'PYTHONPATH': os.pathsep.join((
                str(out / 'original-tests/test-fixture'),
                str(source / 'scripts/internal'),
            )),
        },
    )
    for order in ('main-first', 'child-first'):
        run(
            'real-SI-' + order,
            [
                python,
                '-I',
                '-B',
                tools / 'check_interpreters.py',
                order,
                out / (order + '.json'),
                wheel,
            ],
            360,
        )
    run(
        'real-non-stack-callbacks',
        [python, '-I', '-B', tools / 'check_callback_interleaving.py'],
    )
    if os.name != 'nt':
        run(
            'independent-native-partition-buffers',
            [python, '-I', '-B', tools / 'check_partition_threads.py'],
            120,
        )
    run('pip-check', [python, '-m', 'pip', 'check'])
    qualified = out / 'qualified-release'
    qualified.mkdir()
    (qualified / 'RESULT.json').write_text(
        json.dumps(
            {
                'status': (
                    'PASS_ABI_DISTRIBUTABLE_RECORD_FULL_SUITE_AND_REAL_SI'
                ),
                'distributable': {'path': str(wheel), 'sha256': sha(wheel)},
                'git_head': head,
                'typing_scope': (
                    'No complete psutil strict typing claim; this workflow'
                    ' qualifies native compatibility.'
                ),
            },
            indent=2,
        )
        + '\n'
    )
    assert inputs == {name: sha(source / name) for name in inputs}
    (out / 'PUBLISH_ARTIFACTS.json').write_text(
        json.dumps(
            {
                'status': 'QUALIFIED_ARTIFACTS_NOT_YET_PUBLISHED',
                'version': version,
                'git_head': head,
                'files': {
                    p.relative_to(out).as_posix(): {
                        'sha256': sha(p),
                        'bytes': p.stat().st_size,
                    }
                    for p in (wheel, sdist)
                },
            },
            indent=2,
        )
        + '\n'
    )
    persist('PASSED_ALL_DECLARED_COMPONENT_CHECKS')
except BaseException as error:
    (out / 'FAILURE.txt').write_text(repr(error) + '\n')
    persist('FAILED')
    raise
