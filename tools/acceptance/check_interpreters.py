"""Exercise actual isolated interpreters, module GC, threads and native errors."""

import base64
import csv
import faulthandler
import hashlib
import inspect
import io
import json
import os
import sys
import sysconfig
import threading
import time
import zipfile
from concurrent import interpreters
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path


def initialize(marker, enabled):
    import json
    import os
    import sys

    import psutil

    native = psutil._psplatform.cext
    names = (
        ('TimeoutExpired', 'TimeoutAbandoned')
        if os.name == 'nt'
        else ('ZombieProcessError',)
    )
    native._codex_marker = marker
    native.set_debug(enabled)
    assert native._get_debug() is enabled
    identities = []
    for name in names:
        exception = getattr(native, name)
        exception._codex_marker = marker
        identities.append(id(exception))
    assert not sys._is_gil_enabled()
    assert sys.flags.gil is None
    return json.dumps({
        'native': id(native),
        'exceptions': identities,
        'version': psutil.__version__,
        'path': native.__file__,
    })


def exercise(marker, enabled, fixture, iterations):
    import errno
    import json
    import os
    import sys
    import threading
    from concurrent.futures import ThreadPoolExecutor

    import psutil

    native = psutil._psplatform.cext
    names = (
        ('TimeoutExpired', 'TimeoutAbandoned')
        if os.name == 'nt'
        else ('ZombieProcessError',)
    )
    assert native._codex_marker == marker
    assert native._get_debug() is enabled
    for name in names:
        assert getattr(native, name)._codex_marker == marker
    barrier = threading.Barrier(4)

    def worker(index):
        barrier.wait(timeout=15)
        process = psutil.Process()
        assert process.pid == os.getpid()
        for number in range(iterations):
            assert not sys._is_gil_enabled()
            assert sys.flags.gil is None
            assert native._get_debug() is enabled
            with process.oneshot():
                assert process.memory_info().rss > 0
                assert process.cpu_times().user >= 0
                assert process.num_threads() >= 1
                assert process.name()
            assert process.threads()
            if os.name == 'nt':
                timeout_error = None
                try:
                    native.proc_wait(os.getpid(), 0)
                except native.TimeoutExpired as error:
                    timeout_error = error
                else:
                    raise AssertionError('current process unexpectedly exited')
                assert type(timeout_error)._codex_marker == marker
        if index == 0:
            missing = fixture + '.missing'
            assert not os.path.exists(missing)
            missing_error = None
            try:
                if os.name == 'nt':
                    native.disk_usage(missing)
                else:
                    native.disk_partitions(missing)
            except OSError as error:
                missing_error = error
            assert missing_error is not None
            assert missing_error.errno == errno.ENOENT
            with open(fixture, 'rb'):
                files = process.open_files()
                assert any(
                    os.path.normcase(item.path) == os.path.normcase(fixture)
                    for item in files
                ), (fixture, files)
            assert len(psutil.getloadavg()) == 3
            assert psutil.virtual_memory().total > 0
            assert isinstance(psutil.net_if_addrs(), dict)
        return iterations

    with ThreadPoolExecutor(max_workers=4) as pool:
        completed = sum(pool.map(worker, range(4)))
    assert not sys._is_gil_enabled()
    return json.dumps({
        'marker': marker,
        'completed': completed,
        'gil': sys._is_gil_enabled(),
        'exception_ids': [id(getattr(native, name)) for name in names],
    })


def collect_duplicate_module():
    import gc
    import importlib.util
    import os
    import weakref

    import psutil

    native = psutil._psplatform.cext
    duplicate = importlib.util.module_from_spec(native.__spec__)
    native.__spec__.loader.exec_module(duplicate)
    assert duplicate is not native
    exception_name = (
        'TimeoutExpired' if os.name == 'nt' else 'ZombieProcessError'
    )
    exception = getattr(duplicate, exception_name)
    assert exception is not getattr(native, exception_name)
    before = native._get_debug()
    duplicate.set_debug(not before)
    assert native._get_debug() is before
    assert duplicate._get_debug() is not before
    if os.name == 'nt':
        duplicate.init_loadavg_counter()
        duplicate.init_loadavg_counter()
        assert len(duplicate.getloadavg()) == 3
        try:
            duplicate.proc_wait(os.getpid(), 0)
        except exception:
            pass
        else:
            raise AssertionError('missing native timeout')
    duplicate._cycle = duplicate
    exception._cycle = duplicate
    module_ref = weakref.ref(duplicate)
    exception_ref = weakref.ref(exception)
    del exception, duplicate
    for _ in range(3):
        gc.collect()
    assert module_ref() is None
    assert exception_ref() is None


def validate_wheel(wheel):
    with zipfile.ZipFile(wheel) as archive:
        assert len(archive.namelist()) == len(set(archive.namelist()))
        members = [
            info.filename for info in archive.infolist() if not info.is_dir()
        ]
        (record,) = [
            name for name in members if name.endswith('.dist-info/RECORD')
        ]
        entries = list(csv.reader(io.StringIO(archive.read(record).decode())))
        assert len(entries) == len({row[0] for row in entries})
        assert {row[0] for row in entries} == set(members)
        for name, digest, size in entries:
            data = archive.read(name)
            if name != record:
                assert len(data) == int(size)
                assert (
                    digest
                    == 'sha256='
                    + base64.urlsafe_b64encode(hashlib.sha256(data).digest())
                    .rstrip(b'=')
                    .decode()
                )


def main():
    for operation in (initialize, exercise, collect_duplicate_module):
        assert not inspect.getclosurevars(
            operation
        ).globals, operation.__name__
    faulthandler.dump_traceback_later(40, repeat=True)
    started = time.monotonic()
    order, result_file, wheel_file = sys.argv[1:]
    output = Path(result_file)
    fixture = str(output.with_suffix('.fixture.txt').resolve())
    Path(fixture).write_text('owned psutil read-only process fixture\n')
    assert 'PYTHON_GIL' not in os.environ
    assert sys.flags.gil is None
    assert not sys._is_gil_enabled()
    assert sysconfig.get_config_var('Py_GIL_DISABLED') == 1
    validate_wheel(wheel_file)
    results = {
        'runtime': sys.version,
        'executable': sys.executable,
        'order': order,
        'gil_flag': sys.flags.gil,
        'gil': sys._is_gil_enabled(),
        'rounds': [],
    }
    if order == 'main-first':
        root = json.loads(initialize('main', False))
    else:
        assert order == 'child-first'
        assert 'psutil' not in sys.modules
        root = None
    for round_number in range(6):
        print(
            json.dumps({
                'round': round_number,
                'phase': 'create',
                'elapsed': time.monotonic() - started,
            }),
            flush=True,
        )
        children = [interpreters.create() for _ in range(4)]
        try:
            markers = [f'{round_number}-{i}' for i in range(4)]
            initial = [
                json.loads(child.call(initialize, marker, bool(i % 2)))
                for i, (child, marker) in enumerate(
                    zip(children, markers, strict=True)
                )
            ]
            print(
                json.dumps({
                    'round': round_number,
                    'phase': 'initialized',
                    'elapsed': time.monotonic() - started,
                }),
                flush=True,
            )
            if root is None:
                root = json.loads(initialize('main', False))
            assert len({item['native'] for item in initial + [root]}) == 5
            for slot in range(len(root['exceptions'])):
                assert (
                    len(
                        {item['exceptions'][slot] for item in initial + [root]}
                    )
                    == 5
                )
            barrier = threading.Barrier(4)

            def run(
                index, barrier=barrier, children=children, markers=markers
            ):
                barrier.wait(timeout=15)
                return json.loads(
                    children[index].call(
                        exercise, markers[index], bool(index % 2), fixture, 12
                    )
                )

            with ThreadPoolExecutor(max_workers=4) as pool:
                threaded = list(pool.map(run, range(4)))
            print(
                json.dumps({
                    'round': round_number,
                    'phase': 'threads-complete',
                    'elapsed': time.monotonic() - started,
                }),
                flush=True,
            )
            for child in children:
                print(
                    json.dumps({
                        'round': round_number,
                        'phase': 'duplicate-module-GC',
                        'child': child.id,
                        'elapsed': time.monotonic() - started,
                    }),
                    flush=True,
                )
                child.call(collect_duplicate_module)
            for index in (0, 2):
                print(
                    json.dumps({
                        'round': round_number,
                        'phase': 'close-peer',
                        'child': children[index].id,
                        'elapsed': time.monotonic() - started,
                    }),
                    flush=True,
                )
                children[index].close()
            survivors = [
                json.loads(
                    children[index].call(
                        exercise, markers[index], bool(index % 2), fixture, 2
                    )
                )
                for index in (1, 3)
            ]
            results['rounds'].append({
                'interpreter_ids': [child.id for child in children],
                'initial': initial,
                'concurrent': threaded,
                'survivors_after_peer_close': survivors,
            })
        finally:
            for child in children:
                if child in interpreters.list_all():
                    child.close()
    collect_duplicate_module()
    exercise('main', False, fixture, 4)
    assert not sys._is_gil_enabled()
    assert sys.flags.gil is None
    results['status'] = 'PASS_PSUTIL_NATIVE_INTERPRETER_COMPONENT'
    results['wheel'] = {
        'path': wheel_file,
        'bytes': Path(wheel_file).stat().st_size,
        'sha256': hashlib.sha256(Path(wheel_file).read_bytes()).hexdigest(),
    }
    output.write_text(json.dumps(results, indent=2) + '\n')
    faulthandler.cancel_dump_traceback_later()
    print(
        json.dumps({
            'status': results['status'],
            'order': order,
            'independent_children': 24,
            'parallel_children': 4,
            'threads_per_child': 4,
            'wheel': results['wheel'],
        })
    )


if __name__ == '__main__':
    main()
