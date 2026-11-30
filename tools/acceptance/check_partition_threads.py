"""Read independent, ordinary mount-table fixtures concurrently with GIL off."""

import inspect
import json
import os
import sys
import tempfile
from concurrent import interpreters
from concurrent.futures import ThreadPoolExecutor


def exercise(directory, marker):
    import os
    import sys
    import threading
    from concurrent.futures import ThreadPoolExecutor
    from pathlib import Path

    import psutil

    assert sys.flags.gil is None
    assert not sys._is_gil_enabled()
    native = psutil._psplatform.cext
    barrier = threading.Barrier(8)

    def worker(index):
        identity = f'{marker}-{index}'
        expected = [
            (
                f'device-{identity}-{n}',
                f'/fixture/{identity}/{n}',
                'ext4',
                'rw,fixture=' + identity + ('x' * 12000 if n == 0 else ''),
            )
            for n in range(16)
        ]
        path = Path(directory) / (identity + '.mtab')
        path.write_text(''.join(' '.join(row) + ' 0 0\n' for row in expected))
        barrier.wait(timeout=20)
        for _ in range(40):
            actual = native.disk_partitions(os.fspath(path))
            assert actual == expected, (identity, actual[:1], expected[:1])
        return 40

    with ThreadPoolExecutor(max_workers=8) as pool:
        count = sum(pool.map(worker, range(8)))
    assert not sys._is_gil_enabled()
    return count


def main():
    assert not inspect.getclosurevars(exercise).globals
    assert sys.platform == 'linux'
    assert 'PYTHON_GIL' not in os.environ
    assert sys.flags.gil is None
    assert not sys._is_gil_enabled()
    children = [interpreters.create() for _ in range(4)]
    try:
        with tempfile.TemporaryDirectory(
            prefix='psutil-partition-fixtures-'
        ) as root:
            with ThreadPoolExecutor(max_workers=4) as pool:
                futures = [
                    pool.submit(child.call, exercise, root, f'interpreter-{n}')
                    for n, child in enumerate(children)
                ]
                results = [future.result(timeout=90) for future in futures]
        print(
            json.dumps({
                'status': 'PASS_REAL_PARTITION_THREADS',
                'calls': sum(results),
                'interpreters': len(children),
                'threads_per_interpreter': 8,
                'gil': sys._is_gil_enabled(),
                'runtime': sys.version,
            }),
            flush=True,
        )
    finally:
        for child in children:
            child.close()


if __name__ == '__main__':
    main()
