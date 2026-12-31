#!/bin/sh
# Build official libxslt and libexslt against native Dunit libc and qualified libxml2/zlib.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT to verified native SDK sysroot}"
: "${DUNIT_LLVM_BIN:?set DUNIT_LLVM_BIN to LLVM23.1.5 bin directory}"
: "${DUNIT_BUILTINS:?set DUNIT_BUILTINS to qualified compiler-rt archive}"
: "${DUNIT_LIBXML2_PREFIX:?set DUNIT_LIBXML2_PREFIX to target system directory}"
: "${DUNIT_ZLIB_PREFIX:?set DUNIT_ZLIB_PREFIX to target system directory}"
: "${DESTDIR:?set DESTDIR}"
DUNIT_SYSROOT=$(realpath "$DUNIT_SYSROOT")
DUNIT_LLVM_BIN=$(realpath "$DUNIT_LLVM_BIN")
DUNIT_BUILTINS=$(realpath "$DUNIT_BUILTINS")
DUNIT_LIBXML2_PREFIX=$(realpath "$DUNIT_LIBXML2_PREFIX")
DUNIT_ZLIB_PREFIX=$(realpath "$DUNIT_ZLIB_PREFIX")
DESTDIR=$(realpath -m "$DESTDIR")
export DUNIT_SYSROOT DUNIT_LLVM_BIN DUNIT_BUILTINS DUNIT_LIBXML2_PREFIX DUNIT_ZLIB_PREFIX
unset CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH OBJC_INCLUDE_PATH LIBRARY_PATH PKG_CONFIG_PATH
(cd "$DUNIT_SYSROOT"; sha256sum -c - <<'LIBC'
4c018503f82c25b84898206260c2347ff4b5e54f61a284d550953e2e30b3a138  lib/libc.a
0bf7d10e84d9503a9790717c993f6b0a3da8e664c4b95afe1ac8b1c80288f9a1  lib/crt1.o
00741e79ec4076ba78d36f47ad34875a22d744bd587dcdf2dc40ecd898211826  lib/crti.o
8ed7acba3a8365b6a7290bf6d3e220185c538961dbb1118e170d7699789d832d  lib/crtn.o
LIBC
)
printf '%s  %s\n' 510e2761d5daef95e1471638cc59062e848461755715c26cb8be0c2113fb8030 "$DUNIT_BUILTINS" | sha256sum -c -
(cd "$DUNIT_LIBXML2_PREFIX"; sha256sum -c - <<'LIBXML'
da7492aeaa196df20037efb28c1ed9526ef8894e6260d79762797b4f879bb738  lib/libxml2.a
29bb46867633b5da9ac289f72f8667863a14b7105843f8fa2b16df21b26d0496  include/libxml2/libxml/tree.h
15689e7aee3342c3437471f96e34fadc05806fe7ac5a52962e84744faea0177b  include/libxml2/libxml/xmlversion.h
3062aaa97d435de0afc34630162c0b3c8a994e76854a92a0e3a217b6297545e2  include/libxml2/libxml/parser.h
LIBXML
)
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
if [ -n "${LIBXSLT_SRC:-}" ]; then cp "$LIBXSLT_SRC" "$work/src.tar.xz"; else curl --proto '=https' -fL 'https://download.gnome.org/sources/libxslt/1.1/libxslt-1.1.45.tar.xz' -o "$work/src.tar.xz"; fi
printf '%s  %s\n' 9acfe68419c4d06a45c550321b3212762d92f41465062ca4ea19e632ee5d216e "$work/src.tar.xz" | sha256sum -c -
tar xf "$work/src.tar.xz" --strip-components=1 -C "$work/src"
cat > "$work/target-cc" <<'CC'
#!/bin/bash
set -euo pipefail
resource=$("$DUNIT_LLVM_BIN/clang" -print-resource-dir)
args=(--target=x86_64-unknown-dunit --no-default-config --sysroot="$DUNIT_SYSROOT" -nostdinc -D__DUNIT__=1 -D_GNU_SOURCE -fno-stack-protector -fno-pic -isystem "$DUNIT_SYSROOT/include" -isystem "$resource/include")
for a in "$@"; do case "$a" in -c|-S|-E|-M|-MM|-fsyntax-only|--version|-print-*|-###) exec "$DUNIT_LLVM_BIN/clang" "${args[@]}" "$@";; -v) if [[ $# == 1 ]]; then exec "$DUNIT_LLVM_BIN/clang" "${args[@]}" "$@"; fi;; esac; done
# Configure probes must resolve symbols in a real native link; never resolve host archives.
link=()
for a in "$@"; do case "$a" in
-l*) name=${a#-l}; candidate=; for dir in "$DUNIT_SYSROOT/lib" "$DUNIT_LIBXML2_PREFIX/lib" "$DUNIT_ZLIB_PREFIX/lib"; do if [[ -f "$dir/lib$name.a" ]]; then candidate="$dir/lib$name.a"; break; fi; done; [[ -n "$candidate" ]] || { echo "Missing native target library: $a" >&2; exit 1; }; link+=("$candidate");;
*) link+=("$a");; esac; done
exec "$DUNIT_LLVM_BIN/clang" "${args[@]}" -fuse-ld=lld -nostdlib -static -no-pie "$DUNIT_SYSROOT/lib/crt1.o" "$DUNIT_SYSROOT/lib/crti.o" "${link[@]}" -L"$DUNIT_SYSROOT/lib" -Wl,--start-group "$DUNIT_SYSROOT/lib/libc.a" "$DUNIT_BUILTINS" -Wl,--end-group "$DUNIT_SYSROOT/lib/crtn.o"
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
set(CMAKE_FIND_ROOT_PATH "$DUNIT_SYSROOT" "$DUNIT_LIBXML2_PREFIX" "$DUNIT_ZLIB_PREFIX")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
set(CMAKE_SKIP_RPATH TRUE CACHE BOOL "No host paths" FORCE)
CONFIG
export PKG_CONFIG_LIBDIR="$DUNIT_LIBXML2_PREFIX/lib/pkgconfig:$DUNIT_ZLIB_PREFIX/lib/pkgconfig"
export PKG_CONFIG_SYSROOT_DIR="$(dirname "$DUNIT_LIBXML2_PREFIX")"
# Map only compile-time diagnostic/source paths to a stable virtual source root.
cmake -S "$work/src" -B "$work/build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$work/target.cmake" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/system \
 -DCMAKE_C_FLAGS="-ffile-prefix-map=$work/src=/usr/src/libxslt-1.1.45 -ffile-prefix-map=$work/build=/usr/src/libxslt-1.1.45-build" \
 -DLibXml2_DIR="$DUNIT_LIBXML2_PREFIX/lib/cmake/libxml2" \
 -DZLIB_INCLUDE_DIR="$DUNIT_ZLIB_PREFIX/include" -DZLIB_LIBRARY_RELEASE="$DUNIT_ZLIB_PREFIX/lib/libz.a" \
 -DBUILD_SHARED_LIBS=OFF -DLIBXSLT_WITH_PROGRAMS=OFF -DLIBXSLT_WITH_TESTS=OFF -DLIBXSLT_WITH_PYTHON=OFF
cmake --build "$work/build" -j"${JOBS:-2}"
DESTDIR="$DESTDIR" cmake --install "$work/build"
install -d "$DESTDIR/system/share/licenses/libxslt"
install -m 644 "$work/src/Copyright" "$DESTDIR/system/share/licenses/libxslt/Copyright"
