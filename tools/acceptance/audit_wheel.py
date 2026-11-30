"""Verify original wheel RECORD and the bytes installed by ordinary pip."""

import base64
import csv
import hashlib
import importlib.metadata
import io
import json
import sys
import zipfile
from pathlib import Path


def audit(wheel):
    distribution = importlib.metadata.distribution('psutil')
    files = {}
    with zipfile.ZipFile(wheel) as archive:
        assert len(archive.namelist()) == len(set(archive.namelist()))
        members = [
            info.filename for info in archive.infolist() if not info.is_dir()
        ]
        (record,) = [n for n in members if n.endswith('.dist-info/RECORD')]
        rows = list(csv.reader(io.StringIO(archive.read(record).decode())))
        assert {r[0] for r in rows} == set(members)
        assert len(rows) == len({r[0] for r in rows})
        for name, encoded, size in rows:
            assert not Path(name).is_absolute()
            assert '..' not in Path(name).parts
            data = archive.read(name)
            if name == record:
                assert (encoded, size) == ('', '')
                continue  # pip legitimately adds its own installation records
            digest = hashlib.sha256(data).digest()
            assert (
                encoded == 'sha256=' + base64.urlsafe_b64encode(digest).rstrip(
                    b'='
                ).decode()
            )
            assert len(data) == int(size)
            installed = Path(distribution.locate_file(name))
            assert installed.read_bytes() == data, name
            files[name] = {'sha256': digest.hex(), 'bytes': len(data)}
    return {
        'status': 'PASS_ORIGINAL_WHEEL_AND_INSTALLED_PAYLOAD',
        'files': files,
        'wheel_sha256': hashlib.sha256(Path(wheel).read_bytes()).hexdigest(),
    }


if __name__ == '__main__':
    result = audit(Path(sys.argv[1]))
    destination = Path(sys.argv[2])
    destination.mkdir(exist_ok=False)
    (destination / 'RESULT.json').write_text(
        json.dumps(result, indent=2) + '\n'
    )
    print(result['status'])
