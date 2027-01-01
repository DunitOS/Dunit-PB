#!/usr/bin/env bash
# Source-only opt-in localized runtime compiler candidate; no installation or native proof.
set -euo pipefail
HERE=$(cd -- "$(dirname -- "$0")" && pwd)
: "${LLVM_SOURCE_ARCHIVE:?pinned llvm-project-23.1.5.src.tar.xz}"
: "${DUNIT_LLVM_BIN:?directory containing pinned host clang/lld}"
: "${DUNIT_SYSROOT:?matched Dunit musl SDK root}"
: "${DUNIT_CXX_RUNTIME:?matched opt-in localized libc++ plus strict libc++abi/libunwind packages root}"
: "${DUNIT_BUILTINS:?x86_64 Dunit compiler-rt static archive}"
: "${BUILD_ROOT:?empty dedicated build directory}"
for p in "$LLVM_SOURCE_ARCHIVE" "$DUNIT_LLVM_BIN" "$DUNIT_SYSROOT" "$DUNIT_CXX_RUNTIME" "$DUNIT_BUILTINS" "$BUILD_ROOT"; do
  [[ "$p" == /* ]] || { echo "absolute paths required: $p" >&2; exit 1; }
done
mkdir -p "$BUILD_ROOT"
if [[ -n $(ls -A "$BUILD_ROOT") ]]; then echo "BUILD_ROOT must be empty" >&2; exit 1; fi
check() {
  local sum="$1" path="$2" got
  got=$(sha256sum -- "$path" | cut -d' ' -f1)
  [[ "$got" == "$sum" ]] || { echo "digest mismatch: $path" >&2; exit 1; }
}
check fb50b1eac93ddeb3aa8dab4cfe324dff74f4a9c2bdee6160c9e36188f8d06a6e "$LLVM_SOURCE_ARCHIVE"
check 4c018503f82c25b84898206260c2347ff4b5e54f61a284d550953e2e30b3a138 "$DUNIT_SYSROOT/lib/libc.a"
check 0bf7d10e84d9503a9790717c993f6b0a3da8e664c4b95afe1ac8b1c80288f9a1 "$DUNIT_SYSROOT/lib/crt1.o"
check 00741e79ec4076ba78d36f47ad34875a22d744bd587dcdf2dc40ecd898211826 "$DUNIT_SYSROOT/lib/crti.o"
check 8ed7acba3a8365b6a7290bf6d3e220185c538961dbb1118e170d7699789d832d "$DUNIT_SYSROOT/lib/crtn.o"
check 0bdbeec4aa5a9d7028f68a2f076602ffc439c45dbd966511aa4d01f859beb03c "$DUNIT_SYSROOT/include/dunit/syscall.h"
check f158cf8fed586a99533f0d16de2f5e0b4678a3b5bd2aac619c1d277e7bc2811b "$DUNIT_SYSROOT/include/stdio.h"
check 714a7724b0051be159c0fb7ec7f97c4ff9dd16c22e1be926c957f747cc6a8906 "$DUNIT_SYSROOT/include/string.h"
check ca76e4cb5d4fff73a29cc6b7776859c4034edeb70fdb8642a6d1d20118e03c39 "$DUNIT_CXX_RUNTIME/libcxx/lib/libc++.a"
check a889143a74082f18d566e179b2a0cc4b540550b4418a9b096012361f06c93e2f "$DUNIT_CXX_RUNTIME/libcxxabi/lib/libc++abi.a"
check 22522e0defadcef10f2e4a506747e56e08fa8a8d4b2944dc03b13b7da534a6bf "$DUNIT_CXX_RUNTIME/libunwind/lib/libunwind.a"
check 510e2761d5daef95e1471638cc59062e848461755715c26cb8be0c2113fb8030 "$DUNIT_BUILTINS"
"$DUNIT_LLVM_BIN/clang" --version | head -1 | grep -F 'clang version 23.1.5'
"$DUNIT_LLVM_BIN/ld.lld" --version | head -1 | grep -F '23.1.5'
tar -xJf "$LLVM_SOURCE_ARCHIVE" -C "$BUILD_ROOT"
SRC="$BUILD_ROOT/llvm-project-23.1.5.src"
HOST="$BUILD_ROOT/host-tblgen"
JOBS=${JOBS:-3}
cmake -G Ninja -S "$SRC/llvm" -B "$HOST" -DCMAKE_BUILD_TYPE=Release \
 -DLLVM_ENABLE_PROJECTS=clang -DLLVM_TARGETS_TO_BUILD=X86 \
 -DLLVM_INCLUDE_TESTS=OFF -DCLANG_INCLUDE_TESTS=OFF -DLLVM_INCLUDE_EXAMPLES=OFF \
 -DLLVM_INCLUDE_BENCHMARKS=OFF -DLLVM_INCLUDE_DOCS=OFF \
 -DLLVM_ENABLE_ZLIB=OFF -DLLVM_ENABLE_ZSTD=OFF -DLLVM_ENABLE_LIBXML2=OFF \
 -DLLVM_ENABLE_LIBEDIT=OFF -DLLVM_ENABLE_ASSERTIONS=OFF
cmake --build "$HOST" --target llvm-tblgen clang-tblgen --parallel "$JOBS"
patch -d "$SRC" -p1 < "$HERE/patches/llvm-dunit-localized.patch"
patch -d "$SRC" -p1 < "$HERE/dunit-static-driver/patches/clang-dunit-static-driver.patch"
patch -d "$SRC" -p1 < "$HERE/patches/lld-dunit-shuffle-entropy.patch"
patch -d "$SRC" -p1 < "$HERE/patches/llvm-dunit-stdio-descriptors.patch"
patch -d "$SRC" -p1 < "$HERE/patches/llvm-dunit-vfs-owned-buffer.patch"
patch -d "$SRC" -p1 < "$HERE/patches/llvm-dunit-tool-main-stack.patch"
patch -d "$SRC" -p1 < "$HERE/patches/clang-dunit-link-response.patch"
patch -d "$SRC" -p1 < "$HERE/patches/clang-dunit-filemanager-path-identity.patch"
patch -d "$SRC" -p1 < "$HERE/patches/llvm-dunit-waitpid.patch"
patch -d "$SRC" -p1 < "$HERE/patches/clang-dunit-owned-intermediates.patch"
cmake -G Ninja -S "$SRC/llvm" -B "$BUILD_ROOT/native" \
 -DCMAKE_TOOLCHAIN_FILE="$HERE/toolchain.cmake" -DCMAKE_BUILD_TYPE=MinSizeRel \
 -DLLVM_HOST_TRIPLE=x86_64-unknown-dunit -DLLVM_DEFAULT_TARGET_TRIPLE=x86_64-unknown-dunit \
 -DLLVM_TARGETS_TO_BUILD=X86 -DLLVM_ENABLE_PROJECTS='clang;lld' \
 -DLLVM_TABLEGEN="$HOST/bin/llvm-tblgen" -DCLANG_TABLEGEN="$HOST/bin/clang-tblgen" \
 -DLLVM_NATIVE_TOOL_DIR="$HOST/bin" -DLLVM_ENABLE_THREADS=OFF \
 -DLLVM_ENABLE_BACKTRACES=OFF -DLLVM_ENABLE_CRASH_OVERRIDES=OFF -DLLVM_ENABLE_PLUGINS=OFF \
 -DLLVM_ENABLE_ZLIB=OFF -DLLVM_ENABLE_ZSTD=OFF -DLLVM_ENABLE_LIBXML2=OFF \
 -DLLVM_ENABLE_LIBEDIT=OFF -DLLVM_ENABLE_LIBPFM=OFF -DHAVE_GETRUSAGE=0 \
 -DHAVE_SBRK=0 -DHAVE_DLOPEN=0 -DLLVM_ENABLE_FFI=OFF -DLLVM_ENABLE_ASSERTIONS=OFF \
 -DLLVM_ENABLE_PIC=OFF -DLLVM_INCLUDE_TESTS=OFF -DCLANG_INCLUDE_TESTS=OFF \
 -DLLVM_INCLUDE_EXAMPLES=OFF -DLLVM_INCLUDE_BENCHMARKS=OFF -DLLVM_INCLUDE_DOCS=OFF \
 -DCLANG_SPAWN_CC1=OFF -DCLANG_ENABLE_STATIC_ANALYZER=OFF -DCLANG_ENABLE_ARCMT=OFF -DCLANG_ENABLE_LIBXML2=OFF \
 -DBUILD_SHARED_LIBS=OFF -DLLVM_ENABLE_RPMALLOC=OFF
cmake --build "$BUILD_ROOT/native" --target clang lld --parallel "$JOBS"
# No install to system, no generated package declaration, no native claim.
