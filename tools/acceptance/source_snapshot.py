"""Copy Git-tracked source bytes, independent of output-directory bind aliases."""

import os
import stat
import subprocess
from pathlib import Path


def snapshot(origin, destination, env=None):
    origin, destination = Path(origin).resolve(), Path(destination).resolve()
    names = (
        subprocess.check_output(
            [
                'git',
                '-c',
                'safe.directory=' + str(origin),
                '-C',
                str(origin),
                'ls-files',
                '-z',
            ],
            env=env,
        )
        .decode()
        .split('\0')
    )
    destination.mkdir(parents=True, exist_ok=False)
    copied = []
    for name in names:
        if not name:
            continue
        source = origin / name
        target = destination / name
        assert source.resolve().is_relative_to(origin)
        assert target.resolve().is_relative_to(destination)
        assert source.is_file(), name
        assert not source.is_symlink(), name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(source.read_bytes())
        if os.name == 'posix':
            target.chmod(stat.S_IMODE(source.stat().st_mode))
        copied.append(name)
    return copied
