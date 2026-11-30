"""Check two real C callbacks which resume in a non-stack order."""

import os
import sys

import psutil
from greenlet import greenlet

assert 'PYTHON_GIL' not in os.environ
assert sys.flags.gil is None
assert not sys._is_gil_enabled()
native = psutil._psplatform.cext
events = []


class First:
    def __bool__(self):
        events.append('first-yields')
        second.switch()
        events.append('first-resumes')
        return False


class Second:
    def __bool__(self):
        events.append('second-yields')
        first.switch()
        events.append('second-resumes')
        return True


first = greenlet(lambda: native.set_debug(First()))
second = greenlet(lambda: native.set_debug(Second()))
first.switch()
assert first.dead
assert not second.dead
print('first native callback returned', flush=True)
second.switch()
assert second.dead
assert events == [
    'first-yields',
    'second-yields',
    'first-resumes',
    'second-resumes',
]
if hasattr(native, '_get_debug'):
    assert native._get_debug() is True
assert not sys._is_gil_enabled()
print(
    'PASS_REAL_CALLBACK_INTERLEAVING', psutil.__version__, events, flush=True
)
