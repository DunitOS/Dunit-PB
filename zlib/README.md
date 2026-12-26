# zlib

Upstream: https://github.com/madler/zlib/tree/99623ef7097352da7993ba614161fd6a311e046e
(version 1.4, Zlib license). This is a Dunit native **static** development
library, not a Linux binary. It declares no commands.

Set `DUNIT_SYSROOT` to the built Dunit musl sysroot, `DUNIT_NATIVE_CC` to
DunitOS's native compiler wrapper, `DESTDIR` to a staging directory and
optionally `ZLIB_SRC` to a cached checkout at the pinned revision. The recipe
verifies the exact source commit and builds from a fresh archive. It installs
the archive and headers under `/system/lib` and `/system/include`, and the
upstream license under `/system/share/licenses/zlib`. No host libc headers or
zlib binary are used.

The shipped upstream `test/example.c` was compiled unmodified against the
resulting library and executed in x86_64 DunitOS in QEMU. Its compression,
gzip write/read/seek, streaming, large-buffer inflate, sync and dictionary
checks all succeeded on the actual writable guest `/tmp`. An earlier
attempt to write into unavailable `/data` failed at gzopen and exited 1.
That failure is retained, not counted as success. The two expected Dunit
musl brk-ENOSYS diagnostics are an allocator fallback to native mmap. See
the native receipt, not a claim of full upstream suites or ARM qualification.
