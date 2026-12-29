# Experimental Dunit Clang native static driver

A source-only candidate for upstream LLVM/Clang 23.1.5.
No ready package declaration, compiler binary or native link/execute claim.

The driver selects a dedicated Dunit ToolChain based on the exact OS component
"dunit" of the target triple. The bootstrap permits x86_64 ELF only. It does
not masquerade as Linux, discover host GCC, or depend on a host linker search.
Compile jobs use the actual x86_64-unknown-dunit triple and __DUNIT__=1. The
explicit absolute sysroot supplies musl headers and libc++ headers, with
libc++ wrappers before musl; builtin compiler headers come from the compiler
resource directory.

Link jobs use the adjacent ld.lld executable, an explicit absolute target
sysroot, static ET_EXEC defaults, no dynamic loader, no executable stack,
separate loadable segments, no unresolved symbols, and exact CRT/runtime
filenames. LLVM 23.1.5's --mmap-output-file selects the upstream memory-backed
output buffer. No implicit host GCC or LIBRARY_PATH search is used.
The target sysroot must contain:
* include/, include/c++/v1/
* lib/crt1.o, crti.o, crtn.o
* lib/libc.a, libc++.a, libc++abi.a, libunwind.a
* lib/libclang_rt.builtins-x86_64.a

These files must come from the matching audited Dunit runtime; ordinary file
presence checks in the driver do not authenticate packages. Explicit input
files and -L/-l remain ordinary driver inputs, not a sandbox boundary.

Initial profile deliberately rejects shared/PIE/static-PIE/relocatable links,
foreign linker selections, arbitrary linker argument passthrough and unsupported
target architecture. -nostdlib/-nodefaultlibs/-nostartfiles preserve their actual
effect. No claim for dynamic linking, other architectures, arbitrary toolchain
options, or linker scripts.

Apply patches/clang-dunit-static-driver.patch to a dedicated LLVM 23.1.5
source checkout. Both changed target objects were compiled using the actual
localized Dunit cross compiler configuration and generated upstream headers;
see proofs/native-objects.json. The patched compiler has not yet been linked
or executed; tests/driver-plan.sh is a prospective dry-run/negative witness,
not a completed acceptance result.

The equivalent argument sequence was independently exercised by invoking
the pinned host LLD directly on a real host-cross-compiled C++20 object,
against the exact strict merged SDK and localized runtime archives. Result
94313595c6b4902061a86254e090d2f613f8a101372db97c88d7d46c226f327f
passed the loader ELF gate and current Dunit QEMU: DUNIT_DRIVER_LINK_PLAN_PASS=42,
exit code 0, VFS handles clean. Both mmap-output options produced identical ELF
bytes on the host. FileOutputBuffer.cpp source, not a traced syscall path,
establishes which option selects the anonymous output buffer; Options.td's help
is misleading for this pinned implementation. This is not a successful patched
driver invocation. See proofs/direct-link-plan-qemu.json and tests/direct-driver-probe.cpp.

Native Clang still needs integrated cc1 and a real authorized process/argument
or response-file contract for invoking LLD; the initial target's bounded
argv and file operations are not assumed to be compatible. Qualification
requires compile, link, and execute actual guest C++20 and C++23 sources,
with genuine native cc1, native LLD, exact known runtime, guest exit status,
and no delegated host job.
