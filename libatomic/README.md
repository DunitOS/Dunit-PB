# Native compiler-rt libatomic 23.1.5

Original LLVM compiler-rt `atomic.c` and headers, genuine target pthread backend `_LIBATOMIC_USE_PTHREAD=1`. Provides 16-byte and generic atomic fallback without assuming x86 CMPXCHG16B or borrowing host libatomic. Native QEMU fixture verified compiler-emitted `__atomic_load_16`, `__atomic_store_16`, `__atomic_compare_exchange_16` and consistent 20,000 pair updates by two real pthreads, `lockfree=0`, exit0 and VFS clean. No lock-free 128-bit hardware/jit/Wasm/ARM/runtime-wide claim.

Actual tested archive SHA256 `a3ab0057d29984b8411360781fb80940c20131b8a56370906bfd3122959db491`. Source-only build uses the exact official LLVM archive and verified atomic.c/assembly.h identities. No host dependency substitution. Rebuild of selected original source files, not a complete LLVM toolchain rebuild.

A second clean compilation of the exact selected original LLVM files reproduced the native archive byte-for-byte. The source-only package script additionally checks the full pinned official source archive before extracting these files.
