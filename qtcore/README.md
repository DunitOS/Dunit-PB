# QtCore 6.12.1 — native static application candidate

**Ordinary QCoreApplication startup and event loop now work natively.**
This is still a bounded experimental build, not an installed Qt SDK or a
GUI port. The Dunit-specific guard consumes the actual versioned read-only
process launch state published in OS commit
`a7603c2e329b67a14c099d9d68acbd5ec20f869c`. It accepts only the exact
ordinary-user-process result. Privileged and absent/unsupported states fail
closed; the upstream POSIX guard remains unchanged on other targets.
No synthetic UID, privilege grant, or Linux platform masquerade.

The source is QtBase 6.12.1, official release archive
`qtbase-everywhere-src-6.12.1.tar.xz` (SHA-256
`cd837bb9fd631e20439a04eaa0c2f252f19ad92fdf5adf10229d0fbc2fab2d53`).
Retain its original LICENSES, source notices and applicable Qt licenses in any
future installable distribution. This directory contains source instructions
and patches, not redistributed Qt binaries.

The build uses Dunit's opt-in native static CMake SDK profile from OS
commit `a9b3bab915564b52389acdbe79a6e641aaf5d7df`, frozen LLVM 23.1.5,
the exact static compiler-rt/libunwind/libc++abi/libc++ chain and adapted
musl sysroot from `runtime-inputs.json`. It also requires the actual matching
Qt 6.12.1 host tools archive (SHA-256
`5899353ecfe8ba14012e776914b6d21f539c1cdba3a1710ee6f7d370b2c92581`),
upstream CMake 3.31.6 and Ninja. Source and host-tool archive inputs must be
prepared locally and verified; the script never downloads or installs them.

Set `QTBASE_SRC`, `QT_HOST_ARCHIVE`, `DUNIT_CXX_SDK`, `DUNIT_SYSROOT`,
`DUNIT_CXX_RUNTIME_ROOT`, `DUNIT_LLVM_BIN`, `DUNIT_ABI_INCLUDE`, `CMAKE`,
`CMAKE_ABI_MODULES` and a new absolute `CANDIDATE_DIR`; run
`./build-candidate.sh`. Optional `JOBS` controls parallelism. The exact
profile fingerprints are checked before CMake configure, and feature probes
actually compile/link through the guarded SDK. The script creates three
native static archives and four fixture ELFs in the candidate directory,
not a DESTDIR and not a package manager entry.

Patches:
1. Native platform, scalar x86 and narrow verified libc/C++ adaptation.
2. Fail-closed application admission baseline while no native launch attestation exists.
3. Reproducible ordinary GZip MIME database header (timestamp only; payload
   and CRC unchanged). Two independent source builds otherwise differed
   only in this timestamp; all five library-only-stage artifact digests matched.
4. Consume native launch-state v1 through the exact generated ABI header.
   Two independent prior clean builds rebuilt the adapter and all seven new
   artifact digests matched. The frozen libc sysroot is not mutated.

The library fixture verifies exact Unicode uppercasing and UTF-8/16/32,
binary QByteArray, JSON parsing and serialization, PCRE2 regex, leap date and
version parsing. The application fixture from the same real QtCore
archives additionally verifies actual QCoreApplication construction, a
queued callback and a timer-driven exit. On the new x86 kernel, both 1 and
2 vCPU QEMU tests pass native launch-state owner/thread/exec checks and the
ordinary Qt application exits zero; privileged Qt startup fails with the
expected fatal diagnostic. A legacy kernel without the query returns ENOSYS,
and even an ordinary spawned Qt child refuses to start. VFS handle cleanup
is observed. The adapted musl brk fallback remains visible.

No arbitrary input, network, plugins, QtGui, QtWidgets, QPA, physical
hardware, AArch64, dynamic linking, or general application/security
guarantee is claimed. Next: the real QtGui raster/display/input backend
over Dunit's native window protocol, then Widgets. Installed Qt CMake
exports and staged headers/archives still need their own qualification.

A separately pinned [QtNetwork candidate](../qtnetwork/README.md)
qualifies direct numeric IPv4 TCP and a local HTTP/1.1 fixture.

A separately pinned [QtSql candidate](../qtsql/README.md)
qualifies QSQLITE in-memory transactions, query models, and UTF-8/blob data.

A separately pinned [QtXml candidate](../qtxml/README.md)
qualifies trusted generated DOM parse, edit, and exact serialization.

[Native QThreadPool/QPromise/QFuture witness](threadpool/README.md) uses actual
worker threads. [The original QtConcurrent blocker](concurrent-blocker/README.md)
was resolved in a [separate native configuration](../qtconcurrent/README.md); the fixture is not a functional port.
