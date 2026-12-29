#!/bin/sh
set -eu
: "${DUNIT_SYSROOT:?set verified strict native Dunit SDK sysroot}"
: "${DUNIT_LLVM_BIN:?set LLVM23.1.5 bin directory}"
: "${DUNIT_BUILTINS:?set matching compiler-rt builtins archive}"
: "${DESTDIR:?set install root}"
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
# The generated parser is upstream Bison output. The tested host versions
# are Bison 3.8.2 and M4 1.4.19; no generated runtime is taken from the host.
bison --version | grep -q '3.8.2'
m4 --version | grep -q '1.4.19'
w=$(mktemp -d); trap 'rm -rf -- "$w"' EXIT HUP INT TERM
mkdir "$w/source" "$w/empty-pc"
if [ -n "${XKBCOMMON_SRC:-}" ]; then cp "$XKBCOMMON_SRC" "$w/source.tar.gz"; else curl --proto '=https' -fL 'https://codeload.github.com/xkbcommon/libxkbcommon/tar.gz/refs/tags/xkbcommon-1.13.2' -o "$w/source.tar.gz"; fi
printf 'acc4d5f7c3cbba5f9f8d08d8bdbeede84ecede46792f47929aa9321873385528  %s\n' "$w/source.tar.gz" | sha256sum -c -
tar xf "$w/source.tar.gz" --strip-components=1 -C "$w/source"
cat > "$w/target-cc" <<'CC'
#!/bin/sh
set -eu
S=$DUNIT_SYSROOT; L=$DUNIT_LLVM_BIN; B=$DUNIT_BUILTINS
resource=$("$L/clang" -print-resource-dir)
for a in "$@"; do case "$a" in -c|-S|-E|-M|-MM|-fsyntax-only|--version|-v|-print-*|-###) if [ "$a" != -v ] || [ "$#" -eq 1 ]; then exec "$L/clang" --target=x86_64-unknown-dunit --no-default-config --sysroot="$S" -nostdinc -D__DUNIT__=1 -D_GNU_SOURCE -fno-stack-protector -fno-pic -isystem "$S/include" -isystem "$resource/include" "$@"; fi;; esac; done
exec "$L/clang" --target=x86_64-unknown-dunit --no-default-config --sysroot="$S" -nostdinc -D__DUNIT__=1 -D_GNU_SOURCE -fno-stack-protector -fno-pic -isystem "$S/include" -isystem "$resource/include" -fuse-ld=lld -nostdlib -static -no-pie "$S/lib/crt1.o" "$S/lib/crti.o" "$@" -L"$S/lib" -Wl,--start-group "$S/lib/libc.a" "$B" -Wl,--end-group "$S/lib/crtn.o"
CC
chmod 755 "$w/target-cc"
cat > "$w/cross.ini" <<CROSS
[binaries]
c = '$w/target-cc'
ar = '$DUNIT_LLVM_BIN/llvm-ar'
strip = '$DUNIT_LLVM_BIN/llvm-strip'
pkg-config = 'pkg-config'
[host_machine]
system = 'dunit'
cpu_family = 'x86_64'
cpu = 'x86_64'
endian = 'little'
[properties]
needs_exe_wrapper = true
pkg_config_libdir = '$w/empty-pc'
CROSS
cd "$w"
meson setup build source --cross-file cross.ini --prefix=/system --default-library=static -Dbuildtype=release -Denable-tools=false -Denable-x11=false -Denable-wayland=false -Denable-xkbregistry=false -Denable-bash-completion=false -Dxkb-config-root=/system/share/xkeyboard-config -Dx-locale-root=/system/share/X11/locale
ninja -C build -j"${JOBS:-2}" libxkbcommon.a
DESTDIR="$DESTDIR" meson install -C build --no-rebuild
install -d "$DESTDIR/system/share/licenses/libxkbcommon"
install -m 644 source/LICENSE "$DESTDIR/system/share/licenses/libxkbcommon/LICENSE"
