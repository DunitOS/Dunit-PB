#!/bin/sh
# Explicit GLib C utility core only, not GObject/GIO/GI.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC}"
: "${DUNIT_GLIB_DEPS:?set DUNIT_GLIB_DEPS to merged qualified PCRE2 and zlib DESTDIR}"
: "${DESTDIR:?set DESTDIR}"
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_GLIB_DEPS=$(CDPATH= cd -- "$DUNIT_GLIB_DEPS" && pwd)
DESTDIR=$(realpath -m "$DESTDIR")
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
(cd "$DUNIT_GLIB_DEPS"; sha256sum -c - <<'DEPS'
79a17e764e46803b54327ebbafe2ec16eb0578d0c862e6f7daccc4128aae67ed  system/lib/libpcre2-8.a
f8c5187bc3abd8e0478bf29e812355b3e3b2c6bfdaa4d7c4c044ac7ddac8636f  system/include/pcre2.h
2b33db5fc1f1ef6224d503ae1ac02965effa61ead382264e6b3197c6c02f3047  system/lib/pkgconfig/libpcre2-8.pc
16eb40b0363fbf80da187a3a8b937e664e88a0ec345ec73c38612c8689828209  system/lib/libz.a
19efb0a412bc821426b6e50e94f5a2001011aa7c0ddce9b9fb3aa2ff717f4794  system/lib/pkgconfig/zlib.pc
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
(cd "$work/glib-2.90.3"; patch -p1 < "$here/patches/0001-explicit-core-only-profile.patch")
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
pkg_config_libdir = '$DUNIT_GLIB_DEPS/system/lib/pkgconfig'
sys_root = '$DUNIT_GLIB_DEPS'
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
    -Ddunit_core_only=true -Dtests=false -Dinstalled_tests=false -Ddocumentation=false \
    -Dman-pages=disabled -Dnls=disabled -Dintrospection=disabled -Dselinux=disabled \
    -Dlibmount=disabled -Dxattr=false -Dsysprof=disabled -Ddtrace=disabled \
    -Dsystemtap=disabled -Dlibelf=disabled -Dforce_posix_threads=true
meson compile -C "$work/build" glib-2.0 -j "${JOBS:-2}"
DESTDIR="$work/install" meson install -C "$work/build" --no-rebuild --tags devel
# Stage only the actual utility library and its own headers; no GObject header
# or host utility metadata is advertised by the core-only profile.
install -d "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/lib/glib-2.0/include" "$DESTDIR/system/include/glib-2.0/glib" "$DESTDIR/system/share/licenses/glib-core/LICENSES"
install -m 644 "$work/install/system/lib/libglib-2.0.a" "$DESTDIR/system/lib/"
install -m 644 "$work/install/system/lib/pkgconfig/glib-2.0.pc" "$DESTDIR/system/lib/pkgconfig/"
install -m 644 "$work/install/system/lib/glib-2.0/include/glibconfig.h" "$DESTDIR/system/lib/glib-2.0/include/"
install -m 644 "$work/install/system/include/glib-2.0/glib.h" "$work/install/system/include/glib-2.0/glib-unix.h" "$DESTDIR/system/include/glib-2.0/"
cp -a "$work/install/system/include/glib-2.0/glib/." "$DESTDIR/system/include/glib-2.0/glib/"
install -m 644 "$work/glib-2.90.3/COPYING" "$DESTDIR/system/share/licenses/glib-core/COPYING"
install -m 644 "$work/glib-2.90.3/LICENSES/"*.txt "$DESTDIR/system/share/licenses/glib-core/LICENSES/"
