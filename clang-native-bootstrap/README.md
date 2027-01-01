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

## Stage 1: actual LLVMSupport and LLVMDemangle

The host TableGen tools both completed their genuine upstream build and
reported version 23.1.5. Native target LLVMSupport and LLVMDemangle archives
were built. The precise target profile omits the unused std::ostream adapter
because the pinned libc++ has localization disabled; raw LLVM streams remain.
Cache/ARM architecture digit tests use LLVM ASCII helpers. The Mustache
numeric formatting uses the equivalent six-significant-digit LLVM formatter.
ExponentialBackoff uses real getentropy only for optional scheduling jitter;
without entropy it waits the bounded upper interval, never falsely reporting
random bytes. Only the expired-timeout path was exercised by this fixture.
The fresh-descriptor whole-file MemoryBuffer path uses upstream read-to-EOF
when no offset/explicit alignment was requested; range reads and caller-owned
descriptor semantics are not changed. The previous native fixture returned
code 1 because pread is unsupported by this target. After this change the
same real support library witness passed the exact current kernel: own ELF
read, SHA256("abc"), Mustache JSON rendering with number, path and demangle,
expired backoff, exit 0 and clean VFS handles. Dunit libc fell back from
unsupported brk and mremap calls; no syscall support is inferred.
See proofs/llvm-support-current.json. The proof library was assembled from
the completed CMake archive by replacing the one rebuilt MemoryBuffer object
using the exact CMake command. The source patch is ready for an ordinary
fresh archive rebuild; this recipe has not independently replayed the whole
compiler build. Native Clang/LLD remains in progress.

## Stage 2: native LLVM IR

The ordinary CMake rebuild of LLVMSupport (including MemoryBuffer) exactly
reproduced the previously native-qualified archive SHA-256
a44d5bb35917542747567f16c0008d0f179bae6d1c8f28d1bb0aba90a111a5cb.
Actual LLVMCore, LLVMAsmParser, LLVMTargetParser and dependency archives were
compiled for Dunit and linked into a native ELF. QEMU parsed textual LLVM IR,
verified the module, read the target triple, traversed the real function IR
and constant 17, printed the IR, and refused invalid input. Exit 0 and clean
VFS handles. See proofs/llvm-ir-current.json and tests/build-ir-native-probe.sh.
The MC pseudo-probe and macro nesting diagnostic sources also compile using
LLVM raw string streams instead of the unavailable standard iostream layer;
no diagnostic limit has been removed. This is native IR infrastructure, not
yet C/C++ parsing, generated machine code, native Clang or LLD.

## Localized opt-in compiler candidate

The separate [libc++ localization candidate](../libcxx-localization-candidate)
qualifies actual narrow locale and iostream on Dunit. To avoid needless LLVM
source changes, the opt-in compiler build uses this exact runtime and restores
upstream Mustache, raw_os_ostream, MC pseudo-probe and macro diagnostic
implementations. It retains only necessary native compatibility patches and
applies the dedicated Dunit static driver candidate. The original strict
nonlocalized bootstrap remains unchanged. Use
build-localized-candidate.sh with the localized libc++ archive and matching
strict ABI/unwind/builtins. The separately configured build has passed
native cross-configuration and is compiling actual target components;
the full build script and guest compilation/linking are not yet qualified.
Integrated cc1 is explicitly enabled; native LLD process/argv/response-file
semantics still require real execution validation.

## Stage 3: actual native C object generation and direct LLD

2027-01-01: the pinned localized libc++ archive was freshly rebuilt and
matched its exact SHA-256. A native C/C++ locale, stringstream and iostream
witness on the current Dunit kernel returned 0. The localized compiler build
then completed all 3104 native actions with a narrow LLD entropy adapter:
unseeded section shuffling uses real getentropy or reports the error, while
explicit nonzero seeds remain deterministic.

The initial native driver returned 1 even for --version. Dunit Fstat applies
only to VFS files, not process standard streams; the driver now checks
descriptor existence with the existing F_GETFD instead. The native version
command then returned 0 and identified x86_64-unknown-dunit. Actual cc1
reported the unsupported pread64 in RealFile's own input descriptor; the
Dunit-specific VFS path now rewinds only its owned file descriptor and reads
bounded chunks, preserving explicit size and short-read semantics. No
global pread emulation, invented inode, ABI change or fake-success stub.

After rebuilding the exact affected support library and both executables,
an actual BIOS QEMU TCG guest running the feature-off kernel compiled two
fresh distinct no-header C sources to valid x86-64 ET_REL files and refused
invalid syntax without an output. A separate native test compiled a third
fresh C object, invoked real native LLD through an explicit response file
with spaced paths, verified a static non-WX x86-64 ET_EXEC, and ran it with
exit 41. Both test processes exited 0 with clean VFS handles and all
required markers. See proofs/native-cc1-lld-current.json. These tests are
independent of host compilation of the witness itself.

The fixture tests/clang-link-guest.c has independent object, lld and driver
modes. Build the fixture using the pinned strict SDK and static CRT. Stage
the actual native clang and ld.lld as /app/clang and /app/ld.lld, the fixture
as /app/clang-link-guest, and exact crt1.o, crti.o, crtn.o, libc.a and builtins
under /clang-sdk/lib. Use an isolated developer image (not an installer),
a fresh writable /tmp and sufficient VM memory (2 GiB was used). In the
official harness run `exec /app/clang-link-guest object`, then
`exec /app/clang-link-guest lld`, and wait for each actual process exit.

C/C++ full driver linking, distinct header identity, standard C++ headers,
native package compilation, and Rust/Cargo are still open. The driver
mode is a later C++20/C++23 gate, not a passed result. Do not equate this
no-header C/explicit LLD proof with a complete compiler SDK or release.

## Stage 4: native normal C driver and C++20/C++23

2027-01-01: actual native two-header baseline exhausted the existing
64 KiB main stack; after using the existing bounded Dunit executable stack
note (1 MiB, retained in both tool ELFs), header recursion exposed the
missing real stat file identity. Clang now uses a normalized-path surrogate
within its own FileManager lifetime only when Dunit reports (0,0). The
current namespace has no hardlinks/symlinks; this does not invent a kernel
inode or general mutable-filesystem identity. Actual two different local
headers and repeat normalized . / alias combined and linked to exit 41.

Normal driver compile+link exceeded the 16-slot SpawnArgs interface because
upstream separates cc1 when multiple jobs exist. Both external cc1 and LLD
now use their existing full UTF-8 response formats, keeping multi-job
isolation. LLVM uses the implemented waitpid path rather than wait4;
resource usage is not synthesized. Positive-timeout/poll/cancellation
semantics are not yet guest qualified. Dunit lacks POSIX W_OK; only
driver-created exclusive temporary intermediates use direct output, and
only exact registered regular temporaries use real removal without W_OK.
No broad permission emulation or arbitrary final file replacement.

Actual fresh guest tests on the same feature-off kernel passed all three
modes: distinct headers through real Clang+LLD (exit 41), plain C compilation
and link through the normal native driver (exit 41), and C++20 std::span plus
C++23 std::expected via normal native Clang/LLD and exact localized libc++
(innermost program exits 42 and 73). All three witness processes returned
0, and their fresh private scratch directories were removed; no fault or
VFS leak markers. Full exact SDK and resource headers were staged in the
guest. See proofs/native-driver-cxx-current.json.

This is working native compiler/linker evidence for those tested static
profiles, not qualification of arbitrary packages, existing final output
replacement, all language/runtime API coverage, native Rust/Cargo or a
complete rolling release.

## Stage 5: static C++ exception and archive witness

2027-01-01: an additional fresh guest test generated two independent C++20
translation units inside `/tmp`, compiled both to native x86-64 ET_REL files,
created a static library with native LLVM ar, and linked the ordinary native
Clang/LLD driver against the exact localized C++ SDK. The ELF had a nonempty
PT_GNU_EH_FRAME, RX/RW load segments, no WX segment or dynamic interpreter,
and a nonexecutable stack. The actual program threw a `std::runtime_error`
across the archive boundary, checked `what()`, rethrew, and verified exactly
two RAII destructor calls. It exited 43, the C witness wrapper returned 0,
and the private scratch directory was removed with clean VFS handles.

The same isolated image passed official QEMU TCG gates separately under
SeaBIOS and OVMF (2 vCPUs, 2 GiB), with all required markers and no panic or
user fault. The existing native tools still issue unsupported optional libc
probes; this is static exception qualification, not complete ABI, dynamic
DSO unwind, fstream/thread, or Rust/Cargo qualification. The outer C wrapper
alone was host-cross-bootstrapped; the C++ units and package archive were
created and compiled inside Dunit. See [receipt](proofs/native-cxx-exception-current.json),
[wrapper](tests/clang-cxx-exception-guest.c), [build](tests/build-cxx-exception-guest.sh)
and [gate](tests/cxx-exception-markers.json). Stage the exact 2252 SDK entries,
native Clang, LLD and LLVM ar under `/clang-sdk`, `/clang-res` and `/app`, with
only the wrapper added to a fresh isolated non-installing terminal image.
