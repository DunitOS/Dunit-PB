# Experimental native Clang/LLVM bootstrap (23.1.5)

Source-only work in progress. This directory deliberately has no ready
package.toml, install commands or prebuilt target compiler claim.
The objective is a genuine Dunit-native Clang executable with integrated cc1,
then native LLD, followed by compile/link/execute of trusted C++20 and C++23
fixtures inside Dunit. The host cross compiler is not the native compiler.

## Inputs

* Upstream LLVM source archive: LLVM 23.1.5, SHA-256
  fb50b1eac93ddeb3aa8dab4cfe324dff74f4a9c2bdee6160c9e36188f8d06a6e.
* Host LLVM Linux X64 archive from the existing verified toolchain: SHA-256
  5209ea242e3328691dc13c77067fc89ab896c9fa7255789ba9eaf4ea4140f132.
  Prepare its bin directory externally; version checks in this candidate are
  not a substitute for archive verification.
* Strict matched native runtime: libc.a 4c018503..., libc++ static b2291062...,
  libc++abi static a889143a..., unwind static 22522e0d..., compiler-rt static
  builtins 510e2761.... Complete digests in build-candidate.sh. Current libc
  was rebuilt by the integration lane and verified against this pin.
  The SDK's headers/CRT also require verification before qualification.
* Host dependencies: CMake, Ninja, C/C++ toolchain, patch, tar/xz,
  coreutils. Build independently in a dedicated directory with no ambient
  target network authority. No fetched build scripts are executed by this recipe.

The toolchain emits target objects for x86_64-unknown-dunit. Only the
link-only invocation selects a musl ELF driver and exact pinned LLD to avoid
generic Dunit driver delegation to host GCC. Explicit native CRT/runtime
archives, -nostdlib, static link, separate non-RWX load segments, no executable
stack, no dynamic loader. The LLVM Unix patch is narrow: absolute argv0 for
resource lookup (not authority), conservative unknown mount locality. Unsupported
optional process accounting and dlopen are disabled, not emulated.

## Reproducible candidate

Set the absolute input paths documented at the start of build-candidate.sh,
set an empty BUILD_ROOT, and run it. No host files are installed. Host TableGen
must be the same LLVM version; target programs cannot be used as host generators.

The test fixture in tests/probe.cpp builds genuine upstream
llvm/lib/Demangle/ItaniumDemangle.cpp. LLVM_BUILD_STATIC=1 disables export
annotations in the standalone test; the supplied generated llvm-config.h
is used only by the upstream demangler export annotation header. It checks
exact demangling, invalid input rejection, real read of its own ELF magic at
/app/clang-support-probe, monotonic clock, and guest exit status.
The instrumented probe passed in x86_64 QEMU on a historical kernel and
matched f183d7fb runtime: exact 3 demangle checks, 4 ELF bytes, monotonic
clock, exit 0 and clean VFS handles. Two unsupported brk calls were observed,
so this does not establish a general allocation/per-process resource contract.
See proofs/llvm-demangle-qemu-historical.json.
The standalone C/C++23 fixture checks language and a small standard-library
subset, not completeness. The host cross-build succeeded using the historical
matched f183d7fb runtime; this does not prove cc1 or LLD runs in Dunit.

## Qualification gate

Do not publish to the ready PBC catalog until current main QEMU accepts
the actual native compiler executable, emits ELF ET_REL from guest-supplied
source, links through genuine native LLD with the pinned native CRT/runtime,
and executes the result with exact C++20 and C++23 expected output and exit 0.
Require strict unprivileged workspace semantics, no W+X mappings, no host
compile/link delegation and explicit failure for unsupported operations.
ARM64, arbitrary native workloads, shared libraries, plugins, and full
C++23 standard-library completeness remain unqualified.

Fresh current-main d5b2f9c kernel replay also passed the real LLVM Support witness and exited 0 with clean VFS handles. Native cross CMake configure succeeded with the exact strict 4c018503 libc. Native Support compilation exposed Dunit's missing machine/endian.h fallback, transitive cctype dependency, and wide-string convenience interfaces on the deliberately no-wide libc++ profile. Candidate source patch addresses those scoped incompatibilities; full native compiler build/run remains unqualified. Host TableGen and native build should use separate source trees or apply the native patch only after the host tools finish.
