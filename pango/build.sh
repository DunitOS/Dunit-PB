#!/bin/sh
# Native Dunit Pango core/FT2/Cairo library-only build (target C, native host enum generator).
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC}"
: "${DUNIT_PANGO_DEPS:?set DUNIT_PANGO_DEPS to merged qualified target deps}"
: "${DUNIT_GLIB_MKENUMS:?set DUNIT_GLIB_MKENUMS to exact GLib 2.90.3 host script}"
: "${DESTDIR:?set DESTDIR}"
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_PANGO_DEPS=$(CDPATH= cd -- "$DUNIT_PANGO_DEPS" && pwd)
DUNIT_GLIB_MKENUMS=$(realpath "$DUNIT_GLIB_MKENUMS")
DESTDIR=$(realpath -m "$DESTDIR")
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
printf '%s  %s\n' 5890616642847f75bd24f00010635f1834f3c63ba8cdc679abb28709c83ad4f1 "$DUNIT_GLIB_MKENUMS" | sha256sum -c -
(cd "$DUNIT_PANGO_DEPS"; sha256sum -c "$here/inputs.sha256")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/source" "$work/install" "$work/host-tools"
install -m 755 "$DUNIT_GLIB_MKENUMS" "$work/host-tools/glib-mkenums"
export PATH="$work/host-tools:$PATH" CC="$DUNIT_NATIVE_CC" PKG_CONFIG_PATH=
sha=bab2411e28bfa926997be9846761ca67f6eb333f57d3bd6ef27fc576f9a38aac
url=https://download.gnome.org/sources/pango/1.58/pango-1.58.3.tar.xz
if [ -n "${PANGO_SRC:-}" ]; then
    cp -- "$PANGO_SRC" "$work/source.tar.xz"
else
    curl --proto '=https' -fL "$url" -o "$work/source.tar.xz"
fi
printf '%s  %s\n' "$sha" "$work/source.tar.xz" | sha256sum -c -
tar xf "$work/source.tar.xz" --strip-components=1 -C "$work/source"
(cd "$work/source"; patch -p1 < "$here/patches/0001-dunit-native-library-only-build.patch")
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
pkg_config_libdir = '$DUNIT_PANGO_DEPS/system/lib/pkgconfig'
sys_root = '$DUNIT_PANGO_DEPS'
[built-in options]
c_args = ['-O2', '-U__linux__', '-U__linux', '-Ulinux', '-D__dunit__']
CROSS
# plain + explicit -O2 retains GLib cast checks in upstream Pango.
# Upstream requires and actually links Cairo's Fontconfig support probe.
meson setup "$work/build" "$work/source" --cross-file "$work/cross.ini" \
    --wrap-mode=nofallback --prefix=/system --libdir=lib --buildtype=plain \
    --default-library=static -Db_staticpic=false \
    -Dfontconfig=enabled -Dfreetype=enabled -Dcairo=enabled -Dxft=disabled \
    -Dlibthai=disabled -Dsysprof=disabled -Dintrospection=disabled \
    -Ddocumentation=false -Dman-pages=false -Dbuild-testsuite=false -Dbuild-examples=false
meson compile -C "$work/build" -j "${JOBS:-2}"
DESTDIR="$work/install" meson install -C "$work/build" --no-rebuild
install -d "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/include/pango-1.0/pango" "$DESTDIR/system/share/licenses/pango"
for pkg in pango pangoft2 pangocairo; do
    install -m 644 "$work/install/system/lib/lib$pkg-1.0.a" "$DESTDIR/system/lib/"
done
# The actual upstream FC and OT pkg-config aliases point to pangoft2.
for pkg in pango pangoft2 pangocairo pangofc pangoot; do
    install -m 644 "$work/install/system/lib/pkgconfig/$pkg.pc" "$DESTDIR/system/lib/pkgconfig/"
done
install -m 644 "$work/install/system/include/pango-1.0/pango/"*.h "$DESTDIR/system/include/pango-1.0/pango/"
install -m 644 "$work/source/COPYING" "$DESTDIR/system/share/licenses/pango/COPYING"
