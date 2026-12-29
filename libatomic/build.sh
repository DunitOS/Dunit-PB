#!/bin/bash
set -euo pipefail
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}" "${DUNIT_LLVM_BIN:?set DUNIT_LLVM_BIN}" "${DESTDIR:?set DESTDIR}"
DUNIT_SYSROOT=$(realpath "$DUNIT_SYSROOT"); DUNIT_LLVM_BIN=$(realpath "$DUNIT_LLVM_BIN"); DESTDIR=$(realpath -m "$DESTDIR")
unset CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
printf '%s  %s\n' 4c018503f82c25b84898206260c2347ff4b5e54f61a284d550953e2e30b3a138 "$DUNIT_SYSROOT/lib/libc.a" | sha256sum -c -
"$DUNIT_LLVM_BIN/clang" --version | grep -q '23.1.5'
work=$(mktemp -d); trap 'rm -rf -- "$work"' EXIT HUP INT TERM; cd "$work"
if [[ -n ${LLVM_SRC:-} ]]; then cp "$LLVM_SRC" source.tar.xz; else curl --proto '=https' -fL 'https://github.com/llvm/llvm-project/releases/download/llvmorg-23.1.5/llvm-project-23.1.5.src.tar.xz' -o source.tar.xz; fi
printf '%s\n' 'fb50b1eac93ddeb3aa8dab4cfe324dff74f4a9c2bdee6160c9e36188f8d06a6e  source.tar.xz' | sha256sum -c -
# Extract only original builtins sources/headers and compiler-rt license.
tar xf source.tar.xz llvm-project-23.1.5.src/compiler-rt/lib/builtins llvm-project-23.1.5.src/compiler-rt/LICENSE.TXT
A="$work/llvm-project-23.1.5.src/compiler-rt/lib/builtins"
printf '%s  %s\n' 49460e687fa4d9c32321ade9d06f70740f9389183028922d97d06db97e9c581d "$A/atomic.c" 1bb51fc4748e44a6026c5546fa0526e71e5cf7c5111d46a8bbcd9dcb5c125cef "$A/assembly.h" | sha256sum -c -
resource=$("$DUNIT_LLVM_BIN/clang" -print-resource-dir)
"$DUNIT_LLVM_BIN/clang" --target=x86_64-unknown-dunit --no-default-config --sysroot="$DUNIT_SYSROOT" -nostdinc -D__DUNIT__=1 -D_GNU_SOURCE -fno-stack-protector -fno-pic -isystem "$DUNIT_SYSROOT/include" -isystem "$resource/include" -O2 -D_LIBATOMIC_USE_PTHREAD=1 -I"$A" -c "$A/atomic.c" -o atomic.o
"$DUNIT_LLVM_BIN/llvm-ar" csrD libatomic.a atomic.o
install -d "$DESTDIR/system/lib" "$DESTDIR/system/share/licenses/libatomic"
install -m 644 libatomic.a "$DESTDIR/system/lib/"
install -m 644 "$work/llvm-project-23.1.5.src/compiler-rt/LICENSE.TXT" "$DESTDIR/system/share/licenses/libatomic/"
