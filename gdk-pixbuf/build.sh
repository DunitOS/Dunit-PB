#!/bin/sh
# Build native Dunit GdkPixbuf with upstream built-in PNG and JPEG loaders.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC}"
: "${DUNIT_PIXBUF_DEPS:?set DUNIT_PIXBUF_DEPS to merged qualified target deps}"
: "${DUNIT_GLIB_MKENUMS:?set DUNIT_GLIB_MKENUMS to exact GLib 2.90.3 host script}"
: "${DUNIT_GLIB_GENMARSHAL:?set DUNIT_GLIB_GENMARSHAL to exact GLib 2.90.3 host script}"
: "${DESTDIR:?set DESTDIR}"
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_PIXBUF_DEPS=$(CDPATH= cd -- "$DUNIT_PIXBUF_DEPS" && pwd)
DUNIT_GLIB_MKENUMS=$(realpath "$DUNIT_GLIB_MKENUMS")
DUNIT_GLIB_GENMARSHAL=$(realpath "$DUNIT_GLIB_GENMARSHAL")
DESTDIR=$(realpath -m "$DESTDIR")
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
printf '%s  %s\n' 5890616642847f75bd24f00010635f1834f3c63ba8cdc679abb28709c83ad4f1 "$DUNIT_GLIB_MKENUMS" | sha256sum -c -
printf '%s  %s\n' 21ecb1cdc76480401e87a89fa47adfc10fde43ece8da8c46dda7a8f3cc80ee40 "$DUNIT_GLIB_GENMARSHAL" | sha256sum -c -
(cd "$DUNIT_PIXBUF_DEPS"; sha256sum -c "$here/inputs.sha256")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/source" "$work/install" "$work/host-tools" "$work/deps"
install -m 755 "$DUNIT_GLIB_MKENUMS" "$work/host-tools/glib-mkenums"
install -m 755 "$DUNIT_GLIB_GENMARSHAL" "$work/host-tools/glib-genmarshal"
# Copy only pinned payloads, including dependency-owned codec pkg-config
# records; do not resolve a host library or an extra file.
while read -r hash file; do
  install -D -m 644 "$DUNIT_PIXBUF_DEPS/$file" "$work/deps/$file"
done < "$here/inputs.sha256"
export PATH="$work/host-tools:$PATH" CC="$DUNIT_NATIVE_CC" PKG_CONFIG_PATH=
sha=919f529512961a12e81cd4b4b466a48c3933469e7f9a310c6513cd4fb252ba3c
url=https://download.gnome.org/sources/gdk-pixbuf/2.44/gdk-pixbuf-2.44.8.tar.xz
if [ -n "${GDK_PIXBUF_SRC:-}" ]; then
  cp -- "$GDK_PIXBUF_SRC" "$work/source.tar.xz"
else
  curl --proto '=https' -fL "$url" -o "$work/source.tar.xz"
fi
printf '%s  %s\n' "$sha" "$work/source.tar.xz" | sha256sum -c -
tar xf "$work/source.tar.xz" --strip-components=1 -C "$work/source"
(cd "$work/source"; patch -p1 < "$here/patches/0001-dunit-static-library-only.patch"; patch -p1 < "$here/patches/0002-dunit-bounded-stream-chunk.patch")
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
pkg_config_libdir = '$work/deps/system/lib/pkgconfig'
sys_root = '$work/deps'
[built-in options]
c_args = ['-O2', '-U__linux__', '-U__linux', '-Ulinux', '-D__dunit__', '-ffile-prefix-map=$work=/build/gdk-pixbuf']
CROSS
meson setup "$work/build" "$work/source" --cross-file "$work/cross.ini" \
    --wrap-mode=nofallback --prefix=/system --libdir=lib --buildtype=plain \
    --default-library=static -Db_staticpic=false \
    -Dpng=enabled -Djpeg=enabled -Dbuiltin_loaders=png,jpeg \
    -Dgif=disabled -Dtiff=disabled -Dglycin=disabled -Dandroid=disabled -Dothers=disabled \
    -Dlegacy_xpm=disabled -Dgio_sniffing=false -Dthumbnailer=disabled \
    -Dintrospection=disabled -Ddocumentation=false -Dman=false -Dtests=false -Dinstalled_tests=false
meson compile -C "$work/build" -j "${JOBS:-2}"
DESTDIR="$work/install" meson install -C "$work/build" --no-rebuild
install -d "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/include/gdk-pixbuf-2.0/gdk-pixbuf" "$DESTDIR/system/share/licenses/gdk-pixbuf"
install -m 644 "$work/install/system/lib/libgdk_pixbuf-2.0.a" "$DESTDIR/system/lib/"
install -m 644 "$work/install/system/lib/pkgconfig/gdk-pixbuf-2.0.pc" "$DESTDIR/system/lib/pkgconfig/"
install -m 644 "$work/install/system/include/gdk-pixbuf-2.0/gdk-pixbuf/"*.h "$DESTDIR/system/include/gdk-pixbuf-2.0/gdk-pixbuf/"
install -m 644 "$work/source/COPYING" "$DESTDIR/system/share/licenses/gdk-pixbuf/COPYING"
