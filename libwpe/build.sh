#!/bin/sh
# Real upstream static libwpe profile, separate from WPEWebKit or EGL.
set -eu
: "${DUNIT_CXX_SDK:?verified Dunit tools/sdk}"
: "${DUNIT_LLVM_BIN:?LLVM 23.1.5 bin}"
: "${DUNIT_SYSROOT:?strict qualified runtime sysroot}"
: "${DUNIT_WPE_RUNTIME:?matched strict runtime package directory}"
: "${DUNIT_WPE_BUILTINS:?builtins package directory}"
: "${DUNIT_EPOXY:?qualified libepoxy DESTDIR containing Khronos headers}"
: "${DESTDIR:?destination}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
DESTDIR=$(realpath -m "$DESTDIR")
export DUNIT_LLVM_BIN
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/source" "$work/build"
if [ -n "${LIBWPE_SRC:-}" ]; then cp "$LIBWPE_SRC" "$work/source.tar.xz"; else
 curl --proto '=https' -fL 'https://wpewebkit.org/releases/libwpe-1.16.3.tar.xz' -o "$work/source.tar.xz"
fi
printf 'c880fa8d607b2aa6eadde7d6d6302b1396ebc38368fe2332fa20e193c7ee1420  %s\n' "$work/source.tar.xz" | sha256sum -c -
tar xf "$work/source.tar.xz" --strip-components=1 -C "$work/source"
python3 "$DUNIT_CXX_SDK/dunit_cxx_runtime_project.py" --mode static \
 --sysroot "$DUNIT_SYSROOT" --source-root "$work/source" --llvm-bin "$DUNIT_LLVM_BIN" \
 --libcxx-package "$DUNIT_WPE_RUNTIME/libcxx" --libcxxabi-package "$DUNIT_WPE_RUNTIME/libcxxabi" --libunwind-package "$DUNIT_WPE_RUNTIME/libunwind" \
 --builtins-package "$DUNIT_WPE_BUILTINS" --output "$work/profile"
python3 - "$here/runtime-inputs.json" "$work/profile/runtime.json" <<'PY'
import json,sys
e=json.load(open(sys.argv[1]));p=json.load(open(sys.argv[2]))
if {k:p.get(k) for k in e}!=e:raise SystemExit("unqualified libwpe runtime profile")
PY
cd "$work/build"
mkdir -p headers/EGL headers/KHR
cp "$DUNIT_EPOXY/system/include/EGL/eglplatform.h" headers/EGL/
cp "$DUNIT_EPOXY/system/include/KHR/khrplatform.h" headers/KHR/
sha256sum -c <<'HASH'
25b5391655effcf363a38fa00c3154f356a3eab3d35dc067847875513cf1e441  headers/EGL/eglplatform.h
7b1e01aaa7ad8f6fc34b5c7bdf79ebf5189bb09e2c4d2e79fc5d350623d11e83  headers/KHR/khrplatform.h
HASH
# These are exactly the upstream CMake static library's translation units.
# XKB is disabled by the upstream optional profile; EGL native type declarations
# use Khronos' own opaque pointer option. No GL/EGL implementation is linked.
for name in alloc input-xkb key-unicode pasteboard process renderer-backend-egl renderer-host version view-backend gamepad loader-static; do
 "$work/profile/dunit-runtime-cc" -I../source/include -I../source/src -Iheaders -DEGL_NO_PLATFORM_SPECIFIC_TYPES -DWPE_COMPILATION -std=c17 -O2 -Wall -c "../source/src/$name.c" -o "$name.o"
done
for name in pasteboard-generic pasteboard-noop; do
 "$work/profile/dunit-runtime-cxx" -I../source/include -I../source/src -Iheaders -DEGL_NO_PLATFORM_SPECIFIC_TYPES -DWPE_COMPILATION -std=c++20 -O2 -Wall -c "../source/src/$name.cpp" -o "$name.o"
done
LC_ALL=C; export LC_ALL
"$DUNIT_LLVM_BIN/llvm-ar" rcsD libwpe-1.0.a ./*.o
cp "$here/tests/wpe_probe.c" .
"$work/profile/dunit-runtime-cc" -I../source/include -std=c17 -O2 -Wall -c wpe_probe.c -o wpe_probe.o
"$work/profile/dunit-runtime-cxx" wpe_probe.o libwpe-1.0.a -o wpe_probe
install -d "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/include/wpe-1.0/wpe" "$DESTDIR/system/share/licenses/libwpe"
install -m 644 libwpe-1.0.a "$DESTDIR/system/lib/"
install -m 644 ../source/include/wpe/*.h "$DESTDIR/system/include/wpe-1.0/wpe/"
install -m 644 ../source/COPYING "$DESTDIR/system/share/licenses/libwpe/"
install -m 644 ../source/src/key-unicode.c "$DESTDIR/system/share/licenses/libwpe/key-unicode.c"
cat > "$DESTDIR/system/lib/pkgconfig/wpe-1.0.pc" <<'PC'
prefix=/system
libdir=${prefix}/lib
includedir=${prefix}/include/wpe-1.0
Name: wpe-1.0
Description: WPE embedded platform interface, static Dunit SDK
Version: 1.16.3
Libs: -L${libdir} -lwpe-1.0
Cflags: -I${includedir} -DEGL_NO_PLATFORM_SPECIFIC_TYPES
PC
if [ -n "${DUNIT_WPE_WITNESS:-}" ]; then install -m 755 wpe_probe "$DUNIT_WPE_WITNESS"; fi
