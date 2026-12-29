#!/bin/sh
# Build official libxml2 using exact native Dunit libc and qualified zlib.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT to verified native SDK sysroot}"
: "${DUNIT_LLVM_BIN:?set DUNIT_LLVM_BIN to LLVM23.1.5 bin directory}"
: "${DUNIT_BUILTINS:?set DUNIT_BUILTINS to qualified compiler-rt archive}"
: "${DUNIT_ZLIB_PREFIX:?set DUNIT_ZLIB_PREFIX to target system directory}"
: "${DESTDIR:?set DESTDIR}"
DUNIT_SYSROOT=$(realpath "$DUNIT_SYSROOT")
DUNIT_LLVM_BIN=$(realpath "$DUNIT_LLVM_BIN")
DUNIT_BUILTINS=$(realpath "$DUNIT_BUILTINS")
DUNIT_ZLIB_PREFIX=$(realpath "$DUNIT_ZLIB_PREFIX")
DESTDIR=$(realpath -m "$DESTDIR")
export DUNIT_SYSROOT DUNIT_LLVM_BIN DUNIT_BUILTINS
unset CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH OBJC_INCLUDE_PATH LIBRARY_PATH PKG_CONFIG_PATH
(cd "$DUNIT_SYSROOT"; sha256sum -c - <<'LIBC'
4c018503f82c25b84898206260c2347ff4b5e54f61a284d550953e2e30b3a138  lib/libc.a
0bf7d10e84d9503a9790717c993f6b0a3da8e664c4b95afe1ac8b1c80288f9a1  lib/crt1.o
LIBC
)
printf '%s  %s\n' 510e2761d5daef95e1471638cc59062e848461755715c26cb8be0c2113fb8030 "$DUNIT_BUILTINS" | sha256sum -c -
(cd "$DUNIT_ZLIB_PREFIX"; sha256sum -c - <<'ZLIB'
16eb40b0363fbf80da187a3a8b937e664e88a0ec345ec73c38612c8689828209  lib/libz.a
2c404dcaa08709c2a129aea18f3dad4fb5acc5cb52ef12b6223bf8e78c195801  include/zlib.h
7e5944546a1bdd0b1a447e7fea51c9b808b6db8de9aaa22787de8c09f40e8f2d  include/zconf.h
ZLIB
)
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
export PKG_CONFIG_LIBDIR="$DUNIT_ZLIB_PREFIX/lib/pkgconfig"
export PKG_CONFIG_SYSROOT_DIR="$(dirname "$DUNIT_ZLIB_PREFIX")"
cmake -S "$work/src" -B "$work/build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$work/target.cmake" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/system \
 -DBUILD_SHARED_LIBS=OFF -DLIBXML2_WITH_PROGRAMS=OFF -DLIBXML2_WITH_TESTS=OFF -DLIBXML2_WITH_MODULES=OFF -DLIBXML2_WITH_HTTP=OFF -DLIBXML2_WITH_LEGACY=ON -DLIBXML2_WITH_ICONV=ON -DLIBXML2_WITH_ZLIB=OFF -DLIBXML2_WITH_THREADS=ON -DLIBXML2_WITH_TLS=ON \
 -DZLIB_INCLUDE_DIR="$DUNIT_ZLIB_PREFIX/include" -DZLIB_LIBRARY_RELEASE="$DUNIT_ZLIB_PREFIX/lib/libz.a"
cmake --build "$work/build" -j"${JOBS:-2}"
DESTDIR="$DESTDIR" cmake --install "$work/build"
install -d "$DESTDIR/system/share/licenses/libxml2"
install -m 644 "$work/src/Copyright" "$DESTDIR/system/share/licenses/libxml2/Copyright"
