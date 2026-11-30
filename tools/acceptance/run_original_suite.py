"""Run every upstream test on an explicitly disposable GitHub Actions runner."""

import faulthandler
import json
import os
import sys
from pathlib import Path

assert (
    os.environ.get('GITHUB_ACTIONS') == 'true'
), 'Full suite includes host-clock tests: disposable CI only.'
assert 'PYTHON_GIL' not in os.environ
assert sys.flags.gil is None
assert not sys._is_gil_enabled()
source, out = map(Path, sys.argv[1:])
fixture = out / 'test-fixture'
fixture.mkdir(parents=True, exist_ok=False)
for original in (source / 'tests').rglob('*'):
    if original.is_file():
        destination = (
            fixture / 'tests' / original.relative_to(source / 'tests')
        )
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_bytes(original.read_bytes())
# These must be supplied by the parent before exec: Linux /proc/environ
# represents the initial process environment, not later Python mutations.
assert os.environ['PSUTIL_ROOT_DIR'] == str(source)
assert os.environ['PSUTIL_TESTING'] == '1'
assert os.environ['PYTHONPATH'] == os.pathsep.join(
    (str(fixture), str(source / 'scripts/internal'))
)
os.chdir(fixture)
sys.path.insert(0, str(fixture))
import psutil
import pytest


class Reports:
    def __init__(self):
        self.items = []
        self.reports = []

    def pytest_collection_finish(self, session):
        self.items = [item.nodeid for item in session.items]

    def pytest_runtest_logreport(self, report):
        self.reports.append({
            'nodeid': report.nodeid,
            'when': report.when,
            'outcome': report.outcome,
            'duration': report.duration,
            'longrepr': (
                str(report.longrepr)
                if report.failed or report.skipped
                else None
            ),
        })


reports = Reports()
faulthandler.dump_traceback_later(90, repeat=True)
code = pytest.main(
    ['-c', str(source / 'pyproject.toml'), 'tests', '--durations=20'],
    plugins=[reports],
)
faulthandler.cancel_dump_traceback_later()
assert not sys._is_gil_enabled()
assert sys.flags.gil is None
(out / 'RESULT.json').write_text(
    json.dumps(
        {
            'status': (
                'PASS_FULL_UPSTREAM_SUITE'
                if code == 0
                else 'FAIL_FULL_UPSTREAM_SUITE'
            ),
            'runtime': sys.version,
            'version': psutil.__version__,
            'path': psutil.__file__,
            'gil': sys._is_gil_enabled(),
            'gil_flag': sys.flags.gil,
            'exit_code': int(code),
            'collected': reports.items,
            'reports': reports.reports,
            'explicit_not_run': [],
        },
        indent=2,
    )
    + '\n'
)
raise SystemExit(int(code))
