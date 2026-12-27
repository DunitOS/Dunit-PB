#!/bin/sh
# Regenerate official Unicode 18 tables; do not compile stale release caches.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC}"
: "${DESTDIR:?set DESTDIR}"
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DESTDIR=$(realpath -m "$DESTDIR")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/source" "$work/install"
sha=1de5e8073d035388b71d0b2d452b1da1f8caeea8a7702997b401fe1b6250727f
url=https://github.com/fribidi/fribidi/releases/download/v1.0.18/fribidi-1.0.18.tar.xz
if [ -n "${FRIBIDI_SRC:-}" ]; then
    cp -- "$FRIBIDI_SRC" "$work/source.tar.xz"
else
    curl --proto '=https' -fL "$url" -o "$work/source.tar.xz"
fi
printf '%s  %s\n' "$sha" "$work/source.tar.xz" | sha256sum -c -
tar xf "$work/source.tar.xz" --strip-components=1 -C "$work/source"
# The official tarball carries 14.0.0 cached generated files alongside the
# 18.0.0 data. Meson generates new data, but quoted includes could otherwise
# select the old files in lib/. Remove only these seven regenerable caches.
(cd "$work/source/lib"
 grep -q '^#define FRIBIDI_UNICODE_VERSION "14.0.0"$' fribidi-unicode-version.h
 grep -q '18.0.0 of the' ../gen.tab/unidata/ReadMe.txt
 rm -f fribidi-unicode-version.h arabic-shaping.tab.i bidi-type.tab.i \
       joining-type.tab.i mirroring.tab.i brackets.tab.i brackets-type.tab.i)
export CC="$DUNIT_NATIVE_CC" PKG_CONFIG_PATH=
cat > "$work/cross.ini" <<CROSS
[binaries]
c = '$DUNIT_SYSROOT/bin/dunit-cc'
ar = 'ar'
strip = 'strip'
pkg-config = 'pkg-config'
[host_machine]
system = 'dunit'
cpu_family = 'x86_64'
cpu = 'x86_64'
endian = 'little'
[properties]
needs_exe_wrapper = true
[built-in options]
c_args = ['-U__linux__', '-U__linux', '-Ulinux', '-D__dunit__']
CROSS
meson setup "$work/build" "$work/source" --cross-file "$work/cross.ini" \
    --wrap-mode=nofallback --prefix=/system --libdir=lib --buildtype=release \
    --default-library=static -Ddocs=false -Dbin=false -Dtests=false
meson compile -C "$work/build" -j "${JOBS:-2}"
DESTDIR="$work/install" meson install -C "$work/build" --no-rebuild
grep -qx '#define FRIBIDI_UNICODE_VERSION "18.0.0"' \
    "$work/install/system/include/fribidi/fribidi-unicode-version.h"
strings "$work/install/system/lib/libfribidi.a" > "$work/strings"
grep -qx '18.0.0' "$work/strings"
if grep -qx '14.0.0' "$work/strings"; then echo 'stale generated Unicode version' >&2; exit 1; fi
install -d "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/include/fribidi" "$DESTDIR/system/share/licenses/fribidi"
install -m 644 "$work/install/system/lib/libfribidi.a" "$DESTDIR/system/lib/"
install -m 644 "$work/install/system/lib/pkgconfig/fribidi.pc" "$DESTDIR/system/lib/pkgconfig/"
install -m 644 "$work/install/system/include/fribidi/"*.h "$DESTDIR/system/include/fribidi/"
install -m 644 "$work/source/COPYING" "$DESTDIR/system/share/licenses/fribidi/COPYING"
install -m 644 "$work/source/gen.tab/unidata/ReadMe.txt" "$DESTDIR/system/share/licenses/fribidi/Unicode-ReadMe.txt"
