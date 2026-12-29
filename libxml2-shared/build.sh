#!/bin/sh
# Build official native PIC libxml2 and a standalone hardened shared library.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT to verified native SDK sysroot}"
: "${DUNIT_LLVM_BIN:?set DUNIT_LLVM_BIN to LLVM23.1.5 bin directory}"
: "${DUNIT_BUILTINS:?set DUNIT_BUILTINS to qualified compiler-rt archive}"
: "${DESTDIR:?set DESTDIR}"
DUNIT_SYSROOT=$(realpath "$DUNIT_SYSROOT")
DUNIT_LLVM_BIN=$(realpath "$DUNIT_LLVM_BIN")
DUNIT_BUILTINS=$(realpath "$DUNIT_BUILTINS")
DESTDIR=$(realpath -m "$DESTDIR")
export DUNIT_SYSROOT DUNIT_LLVM_BIN DUNIT_BUILTINS
unset CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH OBJC_INCLUDE_PATH LIBRARY_PATH PKG_CONFIG_PATH
(cd "$DUNIT_SYSROOT"; sha256sum -c - <<'LIBC'
4c018503f82c25b84898206260c2347ff4b5e54f61a284d550953e2e30b3a138  lib/libc.a
0bf7d10e84d9503a9790717c993f6b0a3da8e664c4b95afe1ac8b1c80288f9a1  lib/crt1.o
LIBC
)
printf '%s  %s\n' 510e2761d5daef95e1471638cc59062e848461755715c26cb8be0c2113fb8030 "$DUNIT_BUILTINS" | sha256sum -c -
"$DUNIT_LLVM_BIN/clang" --version | grep -q '23.1.5'
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src" "$work/cmake" "$work/cmake/Platform"
if [ -n "${LIBXML2_SRC:-}" ]; then cp "$LIBXML2_SRC" "$work/src.tar.xz"; else curl --proto '=https' -fL 'https://download.gnome.org/sources/libxml2/2.15/libxml2-2.15.4.tar.xz' -o "$work/src.tar.xz"; fi
printf '%s  %s\n' 98087fd181d9070724f3fbc65c7377db03038eb92bd882374daff44940138821 "$work/src.tar.xz" | sha256sum -c -
tar xf "$work/src.tar.xz" --strip-components=1 -C "$work/src"
cat > "$work/target-cc" <<'CC'
#!/bin/sh
set -eu
resource=$("$DUNIT_LLVM_BIN/clang" -print-resource-dir)
# This recipe only compiles target objects and static CMake probes, not host links.
for a in "$@"; do case "$a" in -c|-S|-E|-M|-MM|-fsyntax-only|--version|-v|-print-*|-###) exec "$DUNIT_LLVM_BIN/clang" --target=x86_64-unknown-dunit --no-default-config --sysroot="$DUNIT_SYSROOT" -nostdinc -D__DUNIT__=1 -D_GNU_SOURCE -fno-stack-protector -fno-pic -isystem "$DUNIT_SYSROOT/include" -isystem "$resource/include" "$@";; esac; done
echo 'libxml2 native compile-only driver: unsupported direct link in static library recipe' >&2
exit 1
CC
chmod 755 "$work/target-cc"
cat > "$work/cmake/Platform/Dunit.cmake" <<'PLATFORM'
set(UNIX 1)
set(CMAKE_EXECUTABLE_SUFFIX "")
set(CMAKE_STATIC_LIBRARY_PREFIX "lib")
set(CMAKE_STATIC_LIBRARY_SUFFIX ".a")
set(CMAKE_SHARED_LIBRARY_PREFIX "lib")
set(CMAKE_SHARED_LIBRARY_SUFFIX ".so")
PLATFORM
cat > "$work/target.cmake" <<CONFIG
set(CMAKE_SYSTEM_NAME Dunit)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
list(APPEND CMAKE_MODULE_PATH "$work/cmake")
set(CMAKE_C_COMPILER "$work/target-cc")
set(CMAKE_C_COMPILER_TARGET x86_64-unknown-dunit)
set(CMAKE_AR "$DUNIT_LLVM_BIN/llvm-ar")
set(CMAKE_RANLIB "$DUNIT_LLVM_BIN/llvm-ranlib")
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(CMAKE_FIND_ROOT_PATH "$DUNIT_SYSROOT")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
set(CMAKE_SKIP_RPATH TRUE CACHE BOOL "No host paths" FORCE)
CONFIG
export PKG_CONFIG_LIBDIR="$DUNIT_SYSROOT/lib/pkgconfig"
export PKG_CONFIG_SYSROOT_DIR="$DUNIT_SYSROOT"
cmake -S "$work/src" -B "$work/build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$work/target.cmake" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/system \
 -DBUILD_SHARED_LIBS=OFF -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DLIBXML2_WITH_PROGRAMS=OFF -DLIBXML2_WITH_TESTS=OFF -DLIBXML2_WITH_MODULES=OFF -DLIBXML2_WITH_HTTP=OFF -DLIBXML2_WITH_LEGACY=OFF -DLIBXML2_WITH_ICONV=ON -DLIBXML2_WITH_ZLIB=OFF -DLIBXML2_WITH_THREADS=ON -DLIBXML2_WITH_TLS=ON
cmake --build "$work/build" -j"${JOBS:-2}"
# Do not install the static archive or conflict with the separately qualified
# static package headers. This profile deliberately disables XML gzip support.
install -d "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/include/libxml2-shared/libxml" "$DESTDIR/system/share/licenses/libxml2-shared"
"$DUNIT_LLVM_BIN/ld.lld" -m elf_x86_64 --sysroot="$DUNIT_SYSROOT" --fatal-warnings --no-undefined \
 -z separate-loadable-segments -z noexecstack -z relro -z now --eh-frame-hdr -shared -soname libxml2.so.16 \
 -o "$DESTDIR/system/lib/libxml2.so.16" "$DUNIT_SYSROOT/lib/crti.o" --whole-archive "$work/build/libxml2.a" --no-whole-archive \
 -L"$DUNIT_SYSROOT/lib" -lc "$DUNIT_BUILTINS" "$DUNIT_SYSROOT/lib/crtn.o"
install -m 644 "$work/src/include/libxml/"*.h "$DESTDIR/system/include/libxml2-shared/libxml/"
install -m 644 "$work/build/libxml/xmlversion.h" "$DESTDIR/system/include/libxml2-shared/libxml/xmlversion.h"
install -m 644 "$work/src/Copyright" "$DESTDIR/system/share/licenses/libxml2-shared/Copyright"
cat > "$DESTDIR/system/lib/pkgconfig/libxml2-shared.pc" <<'PC'
prefix=/system
libdir=${prefix}/lib
includedir=${prefix}/include
Name: libxml2-shared
Description: Native shared XML/HTML parser profile
Version: 2.15.4
Libs: -L${libdir} -l:libxml2.so.16
Cflags: -I${includedir}/libxml2-shared
PC
readelf -W -l -d "$DESTDIR/system/lib/libxml2.so.16" > "$work/elf.txt"
grep -q 'Shared library: \[libc.so\]' "$work/elf.txt"
grep -q 'Library soname: \[libxml2.so.16\]' "$work/elf.txt"
grep -q 'BIND_NOW' "$work/elf.txt"
grep -q 'GNU_RELRO' "$work/elf.txt"
grep -q 'GNU_EH_FRAME' "$work/elf.txt"
if grep -Eq '\((RPATH|RUNPATH|TEXTREL)\)' "$work/elf.txt"; then exit 1; fi
