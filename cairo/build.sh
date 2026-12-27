#!/bin/sh
# Native Cairo CPU, FreeType/Fontconfig and GObject boxed types profile.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC}"
: "${DUNIT_GRAPHICS_STAGE:?set DUNIT_GRAPHICS_STAGE to merged qualified Pixman/FreeType/zlib/Fontconfig/Expat/GLib/GObject dependencies}"
: "${DESTDIR:?set DESTDIR}"
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_GRAPHICS_STAGE=$(CDPATH= cd -- "$DUNIT_GRAPHICS_STAGE" && pwd)
DESTDIR=$(realpath -m "$DESTDIR")
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
(cd "$DUNIT_GRAPHICS_STAGE"; sha256sum -c - <<'PIXMAN'
fddd0a8203dd053073f1f31c72b2ad72f6041e9a507d2a186afdf7a9e78fe334  system/lib/libpixman-1.a
af49363cee8b2340a215e1ea477761c2c867905c17abe129e5778bfc65033f53  system/include/pixman-1/pixman.h
eebbff4b66cbcc98b3ffa16c68a919d4a16dfcffb86cd1fb85faea4f07bcd76b  system/include/pixman-1/pixman-version.h
28f483ddf0b87d5519c5619c589192658691fa9c9313ef390a740bdf7bfb59b0  system/lib/pkgconfig/pixman-1.pc
918d74e5c65a700df492628c8b9c7c2a535b6b3166801ca62b232a3292383806  system/lib/libfreetype.a
16eb40b0363fbf80da187a3a8b937e664e88a0ec345ec73c38612c8689828209  system/lib/libz.a
1e8028d455a85db4dd19b2019a721d56409f802c2223e78ab5199c22f8b33397  system/include/freetype2/ft2build.h
7a343a0240598631b53adea94284d376979f42cf215e6ad7cfe932d96762497b  system/include/freetype2/freetype/freetype.h
6d603cf93792ded201785e32aa113ed175251a61725acf11af7887025aa44413  system/lib/pkgconfig/freetype2.pc
19efb0a412bc821426b6e50e94f5a2001011aa7c0ddce9b9fb3aa2ff717f4794  system/lib/pkgconfig/zlib.pc
2c404dcaa08709c2a129aea18f3dad4fb5acc5cb52ef12b6223bf8e78c195801  system/include/zlib.h
7e5944546a1bdd0b1a447e7fea51c9b808b6db8de9aaa22787de8c09f40e8f2d  system/include/zconf.h
038eaca53db91bd2bea5e33ef178d06f9050e5b781a0b888e3299dde5f6ba912  system/lib/libfontconfig.a
d44cdaa6a46f52c626b8252d8d0e1883af84c536a2de2019123135253fe0ad9d  system/lib/libexpat.a
d6166f03e4ddf5fad7bad76b81985cd1e65d4870a54d9fe55cec9db9559e3202  system/include/fontconfig/fontconfig.h
8dfdb5b7d0392391e74cd9cdb74455fcbebfdcfa75c5d7c6ac59fb5855af31fe  system/include/expat.h
13bbd25c41c2c4bca8b0b32f71023293769fd2b03e547d0f7b391c68a775e1bb  system/lib/pkgconfig/fontconfig.pc
212636a5bd051ec7f9867fef292cdd778de8e56dc105a83917b0d346b39b9cc0  system/lib/pkgconfig/expat.pc
PIXMAN
)
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
printf '%s  %s\n' f183d7fbd4167e97367371052d25b981a6a42ed90935dd73ff5d8c8ce6297bbc "$DUNIT_SYSROOT/lib/libc.a" | sha256sum -c -
(cd "$DUNIT_GRAPHICS_STAGE"; sha256sum -c "$here/gobject-inputs.sha256")
export CC="$DUNIT_NATIVE_CC"
export PKG_CONFIG_PATH=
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
(cd "$work/cairo-1.18.6"; patch -p1 < "$here/patches/0001-dunit-font-read-preflight.patch")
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
pkg_config_libdir = '$DUNIT_GRAPHICS_STAGE/system/lib/pkgconfig'
sys_root = '$DUNIT_GRAPHICS_STAGE'
[built-in options]
c_args = ['-U__linux__', '-U__linux', '-Ulinux', '-U__gnu_linux__', '-D__dunit__']
CROSS
meson setup "$work/build" "$work/cairo-1.18.6" --cross-file "$work/cross.ini" \
    --wrap-mode=nofallback --prefix=/system --libdir=lib --buildtype=release --default-library=static \
    -Dtests=disabled -Dfontconfig=enabled -Dfreetype=enabled -Dpng=disabled \
    -Dzlib=disabled -Dglib=enabled -Dquartz=disabled -Dxcb=disabled -Dxlib=disabled \
    -Dxlib-xcb=disabled -Ddwrite=disabled -Dtee=disabled -Dlzo=disabled \
    -Dgtk2-utils=disabled -Dspectre=disabled -Dsymbol-lookup=disabled
meson compile -C "$work/build" -j "${JOBS:-2}"
DESTDIR="$DESTDIR" meson install -C "$work/build" --no-rebuild
install -d "$DESTDIR/system/share/licenses/cairo"
install -m 644 "$work/cairo-1.18.6/COPYING" "$work/cairo-1.18.6/COPYING-LGPL-2.1" \
    "$work/cairo-1.18.6/COPYING-MPL-1.1" "$DESTDIR/system/share/licenses/cairo/"

# Fail rather than silently packaging the upstream optional component disabled.
test -f "$DESTDIR/system/include/cairo/cairo-gobject.h"
test -f "$DESTDIR/system/lib/pkgconfig/cairo-gobject.pc"
grep -q '^#define CAIRO_HAS_GOBJECT_FUNCTIONS 1$' "$DESTDIR/system/include/cairo/cairo-features.h"
nm -g --defined-only "$DESTDIR/system/lib/libcairo-gobject.a" | grep -q ' T cairo_gobject_surface_get_type$'
