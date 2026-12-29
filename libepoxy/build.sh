#!/bin/sh
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC}"
: "${DESTDIR:?set DESTDIR}"
DUNIT_SYSROOT=$(realpath "$DUNIT_SYSROOT")
CC=$(realpath "$DUNIT_NATIVE_CC")
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$CC" ]
DESTDIR=$(realpath -m "$DESTDIR")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
fetch() {
  local_file=$1 url=$2 sha=$3 dst=$4
  if [ -n "$local_file" ]; then cp -- "$local_file" "$dst"; else curl --proto '=https' -fL "$url" -o "$dst"; fi
  printf '%s  %s\n' "$sha" "$dst" | sha256sum -c -
}
mkdir -p "$work/src" "$work/build/inc/epoxy" "$work/build/inc/EGL" "$work/build/inc/KHR"
fetch "${EPOXY_SRC:-}" https://codeload.github.com/anholt/libepoxy/tar.gz/c84bc9459357a40e46e2fec0408d04fbdde2c973 f12bdba216b7188717376212e524ee03264a643563d71cc1b71bfa93a6f5c024 "$work/source.tgz"
tar -xzf "$work/source.tgz" --strip-components=1 -C "$work/src"
registry=https://raw.githubusercontent.com/KhronosGroup/EGL-Registry/aa39a34729e6d20b0b982e279c351976a5c91075/api
fetch "${EGLPLATFORM_HEADER:-}" "$registry/EGL/eglplatform.h" 25b5391655effcf363a38fa00c3154f356a3eab3d35dc067847875513cf1e441 "$work/build/inc/EGL/eglplatform.h"
fetch "${KHRPLATFORM_HEADER:-}" "$registry/KHR/khrplatform.h" 7b1e01aaa7ad8f6fc34b5c7bdf79ebf5189bb09e2c4d2e79fc5d350623d11e83 "$work/build/inc/KHR/khrplatform.h"
cd "$work/build"
cp ../src/include/epoxy/common.h ../src/include/epoxy/gl.h ../src/include/epoxy/egl.h inc/epoxy/
cat > config.h <<'CONFIG'
#define ENABLE_GLX 0
#define ENABLE_EGL 1
#define ENABLE_X11 0
#define HAVE_KHRPLATFORM_H 1
CONFIG
for api in gl egl; do
  python3 ../src/src/gen_dispatch.py --header --no-source --outputdir=inc/epoxy "../src/registry/$api.xml"
  python3 ../src/src/gen_dispatch.py --source --no-header --outputdir=. "../src/registry/$api.xml"
done
for src in ../src/src/dispatch_common.c ../src/src/dispatch_egl.c gl_generated_dispatch.c egl_generated_dispatch.c; do
  "$CC" -O2 -std=gnu11 -DEGL_NO_PLATFORM_SPECIFIC_TYPES=1 -I. -Iinc -I../src/src -c "$src" -o "$(basename "$src" .c).o"
done
ar crsD libepoxy.a dispatch_common.o dispatch_egl.o gl_generated_dispatch.o egl_generated_dispatch.o
install -d "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/include/epoxy" "$DESTDIR/system/include/EGL" "$DESTDIR/system/include/KHR" "$DESTDIR/system/share/licenses/libepoxy"
install -m 644 libepoxy.a "$DESTDIR/system/lib/"
install -m 644 inc/epoxy/*.h "$DESTDIR/system/include/epoxy/"
install -m 644 inc/EGL/eglplatform.h "$DESTDIR/system/include/EGL/"
install -m 644 inc/KHR/khrplatform.h "$DESTDIR/system/include/KHR/"
install -m 644 ../src/COPYING "$DESTDIR/system/share/licenses/libepoxy/COPYING"
# Khronos license notices are in the verbatim installed headers.
cat > "$DESTDIR/system/lib/pkgconfig/epoxy.pc" <<'PC'
prefix=/system
libdir=${prefix}/lib
includedir=${prefix}/include
epoxy_has_glx=0
epoxy_has_egl=1
epoxy_has_wgl=0

Name: epoxy
Description: OpenGL/EGL dispatch library (no provider on this target)
Version: 1.5.10
Libs: -L${libdir} -lepoxy
Libs.private: -ldl -pthread
Cflags: -I${includedir} -DEGL_NO_PLATFORM_SPECIFIC_TYPES=1
PC
