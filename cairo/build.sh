#!/bin/sh
# Experimental native Cairo CPU image-surface profile.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC}"
: "${DUNIT_PIXMAN_STAGE:?set DUNIT_PIXMAN_STAGE to the qualified Pixman DESTDIR}"
: "${DESTDIR:?set DESTDIR}"
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_PIXMAN_STAGE=$(CDPATH= cd -- "$DUNIT_PIXMAN_STAGE" && pwd)
DESTDIR=$(realpath -m "$DESTDIR")
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
(cd "$DUNIT_PIXMAN_STAGE"; sha256sum -c - <<'PIXMAN'
fddd0a8203dd053073f1f31c72b2ad72f6041e9a507d2a186afdf7a9e78fe334  system/lib/libpixman-1.a
af49363cee8b2340a215e1ea477761c2c867905c17abe129e5778bfc65033f53  system/include/pixman-1/pixman.h
eebbff4b66cbcc98b3ffa16c68a919d4a16dfcffb86cd1fb85faea4f07bcd76b  system/include/pixman-1/pixman-version.h
28f483ddf0b87d5519c5619c589192658691fa9c9313ef390a740bdf7bfb59b0  system/lib/pkgconfig/pixman-1.pc
PIXMAN
)
export CC="$DUNIT_NATIVE_CC" PKG_CONFIG_PATH=
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/cairo-1.18.6"
sha=1c767308174337a74694da0f3ec069c271452163a1ef4540964c50c301f157d4
url=https://cairographics.org/releases/cairo-1.18.6.tar.xz
if [ -n "${CAIRO_SRC:-}" ]; then
    cp -- "$CAIRO_SRC" "$work/source.tar.xz"
else
    curl --proto '=https' -fL "$url" -o "$work/source.tar.xz"
fi
printf '%s  %s\n' "$sha" "$work/source.tar.xz" | sha256sum -c -
tar -xJf "$work/source.tar.xz" --strip-components=1 -C "$work/cairo-1.18.6"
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
pkg_config_libdir = '$DUNIT_PIXMAN_STAGE/system/lib/pkgconfig'
sys_root = '$DUNIT_PIXMAN_STAGE'
CROSS
meson setup "$work/build" "$work/cairo-1.18.6" --cross-file "$work/cross.ini" \
    --wrap-mode=nofallback --prefix=/system --libdir=lib --buildtype=release --default-library=static \
    -Dtests=disabled -Dfontconfig=disabled -Dfreetype=disabled -Dpng=disabled \
    -Dzlib=disabled -Dglib=disabled -Dquartz=disabled -Dxcb=disabled -Dxlib=disabled \
    -Dxlib-xcb=disabled -Ddwrite=disabled -Dtee=disabled -Dlzo=disabled \
    -Dgtk2-utils=disabled -Dspectre=disabled -Dsymbol-lookup=disabled
meson compile -C "$work/build" -j "${JOBS:-2}"
DESTDIR="$DESTDIR" meson install -C "$work/build" --no-rebuild
install -d "$DESTDIR/system/share/licenses/cairo"
install -m 644 "$work/cairo-1.18.6/COPYING" "$work/cairo-1.18.6/COPYING-LGPL-2.1" \
    "$work/cairo-1.18.6/COPYING-MPL-1.1" "$DESTDIR/system/share/licenses/cairo/"
