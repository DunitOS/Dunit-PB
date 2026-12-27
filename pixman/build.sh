#!/bin/sh
# Native software compositing library, generic CPU profile.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC}"
: "${DESTDIR:?set DESTDIR}"
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
DESTDIR=$(realpath -m "$DESTDIR")
export CC="$DUNIT_NATIVE_CC" PKG_CONFIG_PATH=
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/pixman-0.46.4" "$work/pkgconfig-empty"
sha=a098c33924754ad43f981b740f6d576c70f9ed1006e12221b1845431ebce1239
url=https://www.cairographics.org/releases/pixman-0.46.4.tar.xz
if [ -n "${PIXMAN_SRC:-}" ]; then
    cp -- "$PIXMAN_SRC" "$work/source.tar.xz"
else
    curl --proto '=https' -fL "$url" -o "$work/source.tar.xz"
fi
printf '%s  %s\n' "$sha" "$work/source.tar.xz" | sha256sum -c -
tar -xJf "$work/source.tar.xz" --strip-components=1 -C "$work/pixman-0.46.4"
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
pkg_config_libdir = '$work/pkgconfig-empty'
CROSS
meson setup "$work/build" "$work/pixman-0.46.4" --cross-file "$work/cross.ini" \
    --prefix=/system --libdir=lib --buildtype=release --default-library=static \
    -Dtests=disabled -Ddemos=disabled -Dgtk=disabled -Dlibpng=disabled \
    -Dopenmp=disabled -Dmmx=disabled -Dsse2=disabled -Dssse3=disabled \
    -Dgnu-inline-asm=disabled -Dtls=enabled
meson compile -C "$work/build" -j "${JOBS:-2}"
DESTDIR="$DESTDIR" meson install -C "$work/build" --no-rebuild
install -d "$DESTDIR/system/share/licenses/pixman"
install -m 644 "$work/pixman-0.46.4/COPYING" "$DESTDIR/system/share/licenses/pixman/COPYING"
