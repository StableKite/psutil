# StableKite 7.2 maintenance: native interpreter isolation

This fork change targets the existing psutil 7.2 API on Windows and Linux.
It is based on upstream release-7.2.2, commit
`9eea97dd6f1d16ea33f5144c8925f1ce7a0688e1`. Version 7.2.3 is the fork's
candidate version, not an upstream release. The existing 8.0.0 default branch
is a separate API line and is not rolled back by this maintenance change.

## Native state and ownership

Both native modules use positive-size PEP 489 module state. Each owns its
exceptions, debug/testing flags, one-time heap-warning state and ContextVar
reference. GC visits and clears these references. The interpreter dictionary
owns the logical binding key; duplicate native module objects in one
interpreter share that key while retaining separate actual module state.
Wrappers bind and reset a ContextVar token around each C call. The real
module `self` selects state even after a Python callback resumes out of order.
Thread-local storage contains only scalar flags for detached syscalls, never
a borrowed Python object or pointer to another C stack frame. CPython's
normal interpreter and GIL compatibility checks remain enabled.

Windows initializes immutable native addresses once under an SRW lock.
Its PDH query and callback context belong to the module. The callback holds
no Python references and does not call Python. Teardown joins callbacks
before closing the query/event and freeing that native context. If the OS
rejects a join, the native context is retained with a diagnostic instead of
freeing memory still used by a callback. This exceptional OS path has not
been fault-injected and is not claimed as a tested successful cleanup.

The modern Windows open-files worker is backported from the official 8.x
implementation; it owns each call's buffers and preserves the 7.2 helper
signature. The legacy implementation remains for older Python versions.
Linux mount-table parsing likewise adopts upstream's call-owned
`getmntent_r()` buffer. The POSIX user database lock is shared across native
module instances, including builds that advertise independent interpreter
GILs. Linux exports the running interpreter's actual `resource.RLIM_INFINITY`
instead of assuming that the Python constant is signed -1.

## Regression evidence and limits

Acceptance tools exercise real isolated interpreters in both import orders,
parallel interpreter threads, exception and flag isolation, duplicate module
GC, callback interleaving with original greenlet, peer closure and retained
API calls. A separate Linux test compares independent temporary mount-table
fixtures in four interpreters with eight threads each.

No original test IDs are removed. Fixture corrections include:
the base Windows image name for a venv redirector; a real glibc allocation
for positive heap metrics when Python uses mimalloc; and all IPv4 aliases
compared with an independent ctypes conversion of the OS list, retaining
primary-address ioctl checks and MAC/IPv6 assertions. Root-device resolution
and fallback are tested deterministically, disk-usage references query the
same mount path, and the test environment is supplied before process exec.
Signed Celsius readings remain intact; negative Linux readings must match
independent raw sysfs data. Exact positive and negative conversion fixtures
cover both unit systems without changing the sensor implementation.
Heap availability checks distinguish glibc from the named musl libc, matching
the documented glibc-only allocator API. Musl CI supplies procps/GNU reference
commands and Docker's init process to reap orphaned test children. It does
not grant extra container capabilities or change the host configuration.

The five native CI platforms are Windows x64, glibc x64/ARM64 and musl
x64/ARM64. Each selects the newest final free-threaded CPython, requires
natural GIL OFF, and enables the JIT when available. Full upstream tests,
including host-clock tests, run only on disposable CI machines. The
publisher depends on all five jobs and validates a single exact-head set;
maintenance pushes and unchanged-version pushes do not authenticate or
publish. Read and write credentials remain separate.

This document describes the implementation and acceptance contract; it is
not a claim that pending CI jobs passed. Local original pytest failures,
host limitations, untested platforms, strict library typing, coverage and
publication status must be reported separately. Component testing is not
full StableKite acceptance or an independent audit.
