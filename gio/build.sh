#!/bin/sh
# Explicit GIO/GModule/GThread build with call-only GObject; no GIRepository.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC}"
: "${DUNIT_GIO_DEPS:?set DUNIT_GIO_DEPS to merged qualified PCRE2, zlib and libffi-call DESTDIR}"
: "${DESTDIR:?set DESTDIR}"
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_GIO_DEPS=$(CDPATH= cd -- "$DUNIT_GIO_DEPS" && pwd)
DESTDIR=$(realpath -m "$DESTDIR")
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
(cd "$DUNIT_GIO_DEPS"; sha256sum -c - <<'DEPS'
79a17e764e46803b54327ebbafe2ec16eb0578d0c862e6f7daccc4128aae67ed  system/lib/libpcre2-8.a
f8c5187bc3abd8e0478bf29e812355b3e3b2c6bfdaa4d7c4c044ac7ddac8636f  system/include/pcre2.h
2b33db5fc1f1ef6224d503ae1ac02965effa61ead382264e6b3197c6c02f3047  system/lib/pkgconfig/libpcre2-8.pc
16eb40b0363fbf80da187a3a8b937e664e88a0ec345ec73c38612c8689828209  system/lib/libz.a
19efb0a412bc821426b6e50e94f5a2001011aa7c0ddce9b9fb3aa2ff717f4794  system/lib/pkgconfig/zlib.pc
8e8368c2d9625b2bef7b27add645efeff90c48fbe746a2bd4da8322e76ca7fcf  system/lib/libffi-call.a
fa53c0d49b9c3336c78dfa5839ac4d621a6349676aa6063b39adadb08b198074  system/include/libffi-call/ffi.h
b0a7de275adbed9afa80f80728b7e47800fef9fa7cd146363c2a57435532e93f  system/include/libffi-call/ffitarget.h
c5dc6d3249bbf2f63a0b76f355b3dc54dff1511d4c93ab82592c0042ca2bdb4a  system/lib/pkgconfig/libffi-call.pc
DEPS
)
export CC="$DUNIT_NATIVE_CC" PKG_CONFIG_PATH=
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/glib-2.90.3" "$work/install"
sha=03210c169b2e5f122fd7e12070c7423f4fbf9139cecdeb9c6a11ef4d46773574
url=https://download.gnome.org/sources/glib/2.90/glib-2.90.3.tar.xz
if [ -n "${GLIB_SRC:-}" ]; then
    cp -- "$GLIB_SRC" "$work/source.tar.xz"
else
    curl --proto '=https' -fL "$url" -o "$work/source.tar.xz"
fi
printf '%s  %s\n' "$sha" "$work/source.tar.xz" | sha256sum -c -
tar -xJf "$work/source.tar.xz" --strip-components=1 -C "$work/glib-2.90.3"
(cd "$work/glib-2.90.3"; patch -p1 < "$here/patches/0001-explicit-core-only-profile.patch"; patch -p1 < "$here/patches/0002-explicit-gobject-call-profile.patch"; patch -p1 < "$here/patches/0003-explicit-gio-profile.patch")
(cd "$work/glib-2.90.3"; patch -p1 < "$here/patches/0004-dunit-static-optional-lsan.patch")
# Cross properties are the actual x86_64 Dunit witness results, not Linux assumptions.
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
pkg_config_libdir = '$DUNIT_GIO_DEPS/system/lib/pkgconfig'
sys_root = '$DUNIT_GIO_DEPS'
have_c99_vsnprintf = true
have_c99_snprintf = true
have_unix98_printf = true
have_strlcpy = true
va_val_copy = false
growing_stack = false
have_proc_self_cmdline = false
[built-in options]
c_args = ['-U__linux__', '-U__linux', '-Ulinux', '-D__dunit__', '-DG_DUNIT_STATIC_NO_RUNTIME_LSAN=1']
CROSS
meson setup "$work/build" "$work/glib-2.90.3" --cross-file "$work/cross.ini" \
    --wrap-mode=nofallback --prefix=/system --libdir=lib --buildtype=release --default-library=static \
    -Ddunit_gio_only=true -Dtests=false -Dinstalled_tests=false -Ddocumentation=false \
    -Dman-pages=disabled -Dnls=disabled -Dintrospection=disabled -Dselinux=disabled \
    -Dlibmount=disabled -Dxattr=false -Dsysprof=disabled -Ddtrace=disabled \
    -Dsystemtap=disabled -Dlibelf=disabled -Dforce_posix_threads=true
meson compile -C "$work/build" glib-2.0 gobject-2.0 gio-2.0 gmodule-2.0 gthread-2.0 -j "${JOBS:-2}"
DESTDIR="$work/install" meson install -C "$work/build" --no-rebuild --tags devel
# Existing GLib and GObject artifacts must match the published versions.
# Only stage the new GIO and compatibility libraries; no CLI is advertised.
printf '%s  %s\n' 1781852ffdd8316e5cbb65e7d57aafc68432c6c9ed6ae3caa4c611d6e63a0425 "$work/install/system/lib/libglib-2.0.a" | sha256sum -c -
printf '%s  %s\n' 4bbaaedbfb4cdd11cebdf06dc6d934dc35dba4872559df7acd0986352260cf9d "$work/install/system/lib/libgobject-2.0.a" | sha256sum -c -
install -d "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/include/glib-2.0" "$DESTDIR/system/include/gio-unix-2.0" "$DESTDIR/system/share/licenses/gio/LICENSES"
for name in gio gmodule gthread; do
    install -m 644 "$work/install/system/lib/lib$name-2.0.a" "$DESTDIR/system/lib/"
done
# Remove only pkg-config convenience variables that would name absent tools
# or unshipped schema/module directories in this static library profile.
sed '/^schemasdir=/d; /^dtdsdir=/d; /^giomoduledir=/d; /^gio=/d; /^gio_querymodules=/d; /^glib_compile_schemas=/d; /^glib_compile_resources=/d; /^gdbus=/d; /^gdbus_codegen=/d; /^gresource=/d; /^gsettings=/d' \
    "$work/install/system/lib/pkgconfig/gio-2.0.pc" > "$DESTDIR/system/lib/pkgconfig/gio-2.0.pc"
for name in gio-unix gmodule gmodule-export gmodule-no-export gthread; do
    install -m 644 "$work/install/system/lib/pkgconfig/$name-2.0.pc" "$DESTDIR/system/lib/pkgconfig/"
done
install -m 644 "$work/install/system/include/glib-2.0/gmodule.h" "$DESTDIR/system/include/glib-2.0/"
cp -a "$work/install/system/include/glib-2.0/gio" "$work/install/system/include/glib-2.0/gmodule" "$DESTDIR/system/include/glib-2.0/"
cp -a "$work/install/system/include/gio-unix-2.0/." "$DESTDIR/system/include/gio-unix-2.0/"
install -m 644 "$work/glib-2.90.3/COPYING" "$DESTDIR/system/share/licenses/gio/COPYING"
install -m 644 "$work/glib-2.90.3/LICENSES/"*.txt "$DESTDIR/system/share/licenses/gio/LICENSES/"
