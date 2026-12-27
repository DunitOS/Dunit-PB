# QtCore 6.12.1 — native static library-only candidate

**Not an installable Qt package; Qt application startup remains blocked.**
The source build uses native Dunit x86_64, not a Linux binary or Linux platform
macros. Ordinary QtCore data types are independently exercised, without
constructing QCoreApplication. The native application constructor explicitly
refuses an unattested launch. The upstream POSIX credential check is unchanged
on other targets. No synthetic UID/effective UID, constant auxv attestation,
credential-check bypass, added authority, or new public ABI is introduced.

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
`DUNIT_CXX_RUNTIME_ROOT`, `DUNIT_LLVM_BIN`, `CMAKE`,
`CMAKE_ABI_MODULES` and a new absolute `CANDIDATE_DIR`; run
`./build-candidate.sh`. Optional `JOBS` controls parallelism. The exact
profile fingerprints are checked before CMake configure, and feature probes
actually compile/link through the guarded SDK. The script creates three
native static archives and two fixture ELFs in the candidate directory,
not a DESTDIR and not a package manager entry.

Patches:
1. Native platform, scalar x86 and narrow verified libc/C++ adaptation.
2. Fail-closed application admission while no native launch attestation exists.
3. Reproducible ordinary GZip MIME database header (timestamp only; payload
   and CRC unchanged). Two independent source builds otherwise differed
   only in this timestamp; all five final artifact digests match.

The native fixtures verify exact Unicode uppercasing and UTF-8/16/32,
binary QByteArray, JSON parsing and serialization, PCRE2 regex, leap date and
version parsing, and explicit refusal of application initialization. The
ordinary library fixture exits zero; the negative fixture terminates with
the expected fatal diagnostic without reaching application code; both leave
VFS handles clean. The receipt is bounded to the named x86_64 QEMU kernel
snapshot; the adapted musl brk fallback remains visible. No arbitrary input,
network, plugins, QtGui, QtWidgets, QPA, physical hardware, AArch64,
dynamic linking, or general application/security guarantee is claimed.

Next: define a versioned read-only native launch contract in the Dunit ABI
through the project's normal architectural approval process. A privileged
or unsupported launch must not be mistaken for an ordinary verified session.
After qualification, update the Dunit-only branch of the Qt guard to consume
that real contract and prove ordinary application startup, queue/timer,
and failure paths before proceeding to QtGui and a native QPA backend.
