#!/usr/bin/env bash
# Build the bounded real target IR archive witness, not the compiler.
set -euo pipefail
: "${DUNIT_LLVM_BIN:?pinned host LLVM bin}"
: "${DUNIT_SYSROOT:?matched strict Dunit SDK sysroot}"
: "${DUNIT_CXX_RUNTIME:?matched static C++ packages}"
: "${DUNIT_BUILTINS:?matched target builtins archive}"
: "${LLVM_SRC:?patched upstream llvm directory}"
: "${LLVM_BUILD:?configured native target build directory}"
: "${OUTPUT:?absolute fresh output directory}"
mkdir -p "$OUTPUT"
test ! -e "$OUTPUT/llvm-ir-native"
HERE=$(cd -- "$(dirname -- "$0")" && pwd)
B="$DUNIT_LLVM_BIN"; S="$DUNIT_SYSROOT"; P="$DUNIT_CXX_RUNTIME"; RT="$DUNIT_BUILTINS"
cmake --build "$LLVM_BUILD" --target LLVMAsmParser LLVMCore LLVMRemarks LLVMBitstreamReader LLVMTargetParser LLVMBinaryFormat LLVMSupport LLVMDemangle --parallel "${JOBS:-3}"
"$B/clang++" --no-default-config --target=x86_64-unknown-dunit --sysroot="$S" -nostdinc \
  -isystem "$P/libcxx/include/c++/v1" -isystem "$S/include" -isystem "$B/../lib/clang/23/include" \
  -D_GNU_SOURCE -D__DUNIT__=1 -DLLVM_BUILD_STATIC=1 -fno-stack-protector \
  -ffunction-sections -fdata-sections -fno-pic -fno-rtti -fno-exceptions -std=c++20 -Oz \
  -I"$LLVM_SRC/include" -I"$LLVM_BUILD/include" -c "$HERE/ir_native_probe.cpp" -o "$OUTPUT/probe.o"
"$B/clang++" --no-default-config --target=x86_64-unknown-linux-musl --ld-path="$B/ld.lld" \
  --sysroot="$S" -nostdlib -static -Wl,-z,separate-loadable-segments,-z,noexecstack,-z,relro,-z,now,--gc-sections,--no-undefined \
  "$S/lib/crt1.o" "$S/lib/crti.o" "$OUTPUT/probe.o" -o "$OUTPUT/llvm-ir-native" \
  -Wl,--start-group "$LLVM_BUILD/lib/libLLVMAsmParser.a" "$LLVM_BUILD/lib/libLLVMCore.a" "$LLVM_BUILD/lib/libLLVMRemarks.a" "$LLVM_BUILD/lib/libLLVMBitstreamReader.a" "$LLVM_BUILD/lib/libLLVMTargetParser.a" "$LLVM_BUILD/lib/libLLVMBinaryFormat.a" "$LLVM_BUILD/lib/libLLVMSupport.a" "$LLVM_BUILD/lib/libLLVMDemangle.a" \
  "$P/libcxx/lib/libc++.a" "$P/libcxxabi/lib/libc++abi.a" "$P/libunwind/lib/libunwind.a" "$RT" "$S/lib/libc.a" -Wl,--end-group "$S/lib/crtn.o"
