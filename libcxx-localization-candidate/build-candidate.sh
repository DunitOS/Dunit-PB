#!/usr/bin/env bash
# Explicit opt-in local build; not a ready package installer.
set -euo pipefail
HERE=$(cd -- "$(dirname -- "$0")" && pwd)
: "${LLVM_SOURCE_ARCHIVE:?Official pinned llvm-project-23.1.5.src.tar.xz}"
: "${DUNIT_LLVM_BIN:?Verified LLVM 23.1.5 host bin directory}"
: "${DUNIT_SYSROOT:?Strict Dunit SDK sysroot with libc digest 4c018503...}"
: "${DUNIT_CXX_RUNTIME:?Existing strict libcxxabi/libunwind packages root}"
: "${DUNIT_BUILTINS:?Existing exact target compiler-rt builtins archive}"
: "${BUILD_ROOT:?New isolated build root}"
for p in "$LLVM_SOURCE_ARCHIVE" "$DUNIT_LLVM_BIN" "$DUNIT_SYSROOT" "$DUNIT_CXX_RUNTIME" "$DUNIT_BUILTINS" "$BUILD_ROOT"; do
  [[ "$p" == /* ]] || { echo "absolute inputs required" >&2; exit 1; }
done
mkdir -p "$BUILD_ROOT"
[[ -z $(ls -A "$BUILD_ROOT") ]] || { echo "BUILD_ROOT must be empty" >&2; exit 1; }
check() { local got; got=$(sha256sum -- "$2" | cut -d' ' -f1); [[ "$got" == "$1" ]] || { echo "digest mismatch: $2" >&2; exit 1; }; }
B="$DUNIT_LLVM_BIN"
S="$DUNIT_SYSROOT"
P="$DUNIT_CXX_RUNTIME"
check fb50b1eac93ddeb3aa8dab4cfe324dff74f4a9c2bdee6160c9e36188f8d06a6e "$LLVM_SOURCE_ARCHIVE"
check 4c018503f82c25b84898206260c2347ff4b5e54f61a284d550953e2e30b3a138 "$S/lib/libc.a"
check 0bf7d10e84d9503a9790717c993f6b0a3da8e664c4b95afe1ac8b1c80288f9a1 "$S/lib/crt1.o"
check 00741e79ec4076ba78d36f47ad34875a22d744bd587dcdf2dc40ecd898211826 "$S/lib/crti.o"
check 8ed7acba3a8365b6a7290bf6d3e220185c538961dbb1118e170d7699789d832d "$S/lib/crtn.o"
check 0bdbeec4aa5a9d7028f68a2f076602ffc439c45dbd966511aa4d01f859beb03c "$S/include/dunit/syscall.h"
check f158cf8fed586a99533f0d16de2f5e0b4678a3b5bd2aac619c1d277e7bc2811b "$S/include/stdio.h"
check 714a7724b0051be159c0fb7ec7f97c4ff9dd16c22e1be926c957f747cc6a8906 "$S/include/string.h"
check a889143a74082f18d566e179b2a0cc4b540550b4418a9b096012361f06c93e2f "$P/libcxxabi/lib/libc++abi.a"
check 22522e0defadcef10f2e4a506747e56e08fa8a8d4b2944dc03b13b7da534a6bf "$P/libunwind/lib/libunwind.a"
check 510e2761d5daef95e1471638cc59062e848461755715c26cb8be0c2113fb8030 "$DUNIT_BUILTINS"
"$B/clang" --version | head -1 | grep -F 'clang version 23.1.5'
"$B/ld.lld" --version | head -1 | grep -F '23.1.5'
tar -xJf "$LLVM_SOURCE_ARCHIVE" -C "$BUILD_ROOT"
SRC="$BUILD_ROOT/llvm-project-23.1.5.src"
patch -d "$SRC" -p1 < "$HERE/patches/libcxx-dunit-locale.patch"
W="$BUILD_ROOT/build"
F="--no-default-config -march=x86-64 -nostdinc -isystem $S/include -isystem $B/../lib/clang/23/include -D_GNU_SOURCE -D__DUNIT__=1 -fasynchronous-unwind-tables -fno-stack-protector"
cmake -S "$SRC/runtimes" -B "$W" -G Ninja \
 -DCMAKE_BUILD_TYPE=Release -DCMAKE_SYSTEM_NAME=Generic -DCMAKE_SYSTEM_PROCESSOR=x86_64 \
 -DCMAKE_SYSROOT="$S" -DCMAKE_C_COMPILER="$B/clang" -DCMAKE_CXX_COMPILER="$B/clang++" -DCMAKE_ASM_COMPILER="$B/clang" -DCMAKE_AR="$B/llvm-ar" -DCMAKE_NM="$B/llvm-nm" -DCMAKE_RANLIB="$B/llvm-ranlib" \
 -DCMAKE_C_COMPILER_TARGET=x86_64-unknown-dunit -DCMAKE_CXX_COMPILER_TARGET=x86_64-unknown-dunit -DCMAKE_ASM_COMPILER_TARGET=x86_64-unknown-dunit \
 -DCMAKE_C_FLAGS="$F" -DCMAKE_CXX_FLAGS="$F" -DCMAKE_ASM_FLAGS="$F" \
 -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
 -DLLVM_DEFAULT_TARGET_TRIPLE=x86_64-unknown-dunit -DLLVM_ENABLE_RUNTIMES='libunwind;libcxxabi;libcxx' -DLLVM_INCLUDE_TESTS=OFF -DLLVM_INCLUDE_DOCS=OFF \
 -DLIBCXX_ENABLE_STATIC=ON -DLIBCXX_ENABLE_SHARED=OFF -DLIBCXX_USE_COMPILER_RT=ON -DLIBCXX_HAS_MUSL_LIBC=ON -DLIBCXX_HAS_PTHREAD_API=ON \
 -DLIBCXX_ENABLE_LOCALIZATION=ON -DLIBCXX_ENABLE_WIDE_CHARACTERS=OFF -DLIBCXX_ENABLE_FILESYSTEM=ON -DLIBCXX_ENABLE_TIME_ZONE_DATABASE=OFF -DLIBCXX_ENABLE_RANDOM_DEVICE=OFF -DLIBCXX_INSTALL_MODULES=OFF -DLIBCXX_HAS_PTHREAD_LIB=OFF -DLIBCXX_HAS_RT_LIB=OFF -DLIBCXX_HAS_ATOMIC_LIB=OFF \
 -DLIBCXXABI_ENABLE_STATIC=ON -DLIBCXXABI_ENABLE_SHARED=OFF -DLIBCXXABI_HAS_PTHREAD_API=ON -DLIBCXXABI_USE_COMPILER_RT=ON -DLIBCXXABI_HAS_CXA_THREAD_ATEXIT_IMPL=OFF -DLIBCXXABI_HAS_PTHREAD_LIB=OFF \
 -DLIBUNWIND_ENABLE_STATIC=ON -DLIBUNWIND_ENABLE_SHARED=OFF -DLIBUNWIND_USE_COMPILER_RT=ON -DLIBUNWIND_HAS_DL_LIB=OFF -DLIBUNWIND_HAS_PTHREAD_LIB=OFF
python3 - "$W/compile_commands.json" <<'PY'
import json,shlex,sys
from pathlib import Path
rows=[x for x in json.load(open(sys.argv[1])) if "cxx_static.dir" in x.get("output","")]
assert len(rows)==53
assert all({"--target=x86_64-unknown-dunit","-nostdinc","-D__DUNIT__=1"} <= set(shlex.split(x["command"])) for x in rows)
assert {"locale.cpp","iostream.cpp","ios.cpp","ostream.cpp","regex.cpp"} <= {Path(x["file"]).name for x in rows}
PY
cmake --build "$W" --target cxx_static --parallel "${JOBS:-2}"
grep -Fx '#define _LIBCPP_HAS_LOCALIZATION 1' "$W/include/c++/v1/__config_site"
grep -Fx '#define _LIBCPP_HAS_WIDE_CHARACTERS 0' "$W/include/c++/v1/__config_site"
"$B/clang++" --target=x86_64-unknown-dunit --sysroot="$S" --no-default-config -march=x86-64 -nostdinc -isystem "$W/include/c++/v1" -isystem "$S/include" -isystem "$B/../lib/clang/23/include" -D_GNU_SOURCE -D__DUNIT__=1 -std=c++20 -O2 -ffunction-sections -fdata-sections -fno-stack-protector -fasynchronous-unwind-tables -c "$HERE/tests/locale-probe.cpp" -o "$BUILD_ROOT/locale-probe.o"
# Explicitly use the original strict ABI/unwind, not incidental new support archives.
"$B/clang++" --target=x86_64-unknown-linux-musl --ld-path="$B/ld.lld" --sysroot="$S" --no-default-config -nostdlib -static -Wl,-z,separate-loadable-segments,-z,noexecstack,-z,relro,-z,now,--gc-sections,--no-undefined,--eh-frame-hdr "$S/lib/crt1.o" "$S/lib/crti.o" "$BUILD_ROOT/locale-probe.o" -o "$BUILD_ROOT/locale-probe" -Wl,--start-group "$W/lib/libc++.a" "$P/libcxxabi/lib/libc++abi.a" "$P/libunwind/lib/libunwind.a" "$DUNIT_BUILTINS" "$S/lib/libc.a" -Wl,--end-group "$S/lib/crtn.o"
sha256sum "$W/lib/libc++.a" "$BUILD_ROOT/locale-probe"
# No install. Run the fixture via actual Dunit QEMU as /app/locale-probe.
