#!/bin/sh
# Build the genuine upstream native static GIO OpenSSL TLS backend.
set -eu
: "${DUNIT_TARGET_CC:?set native Dunit target C wrapper}"
: "${DUNIT_TARGET_AR:?set native target archiver}"
: "${DUNIT_TARGET_STRIP:?set target-compatible strip utility}"
: "${DUNIT_GIO_TLS_DEPS:?set merged native GIO and OpenSSL dependency root}"
: "${DESTDIR:?set install root}"
DUNIT_TARGET_CC=$(realpath "$DUNIT_TARGET_CC"); DUNIT_TARGET_AR=$(realpath "$DUNIT_TARGET_AR"); DUNIT_TARGET_STRIP=$(realpath "$DUNIT_TARGET_STRIP"); DUNIT_GIO_TLS_DEPS=$(realpath "$DUNIT_GIO_TLS_DEPS"); DESTDIR=$(realpath -m "$DESTDIR")
export PKG_CONFIG_PATH=
(cd "$DUNIT_GIO_TLS_DEPS"; sha256sum -c - <<'DEPS'
04b66a99f6d4f766ade86a7e563ce0f8f0cc88e984278eee85c011594f42287a  system/lib/libgio-2.0.a
1781852ffdd8316e5cbb65e7d57aafc68432c6c9ed6ae3caa4c611d6e63a0425  system/lib/libglib-2.0.a
4bbaaedbfb4cdd11cebdf06dc6d934dc35dba4872559df7acd0986352260cf9d  system/lib/libgobject-2.0.a
b2ecd47370abebc7fbfbcbb0f0e2ffa643a03f289de0a23e80f9d997d0da5f3b  system/lib/libgmodule-2.0.a
8a22a633c0ad6c3ba590aace251ee4171e14e9d4b08a79e921546b77b3e0beb2  system/lib/libcrypto.a
c7db36f6da732915685b45d3dac396b06d9b64df94529bd5b119eade5e111b1b  system/lib/libssl.a
DEPS
)
w=$(mktemp -d); trap 'rm -rf -- "$w"' EXIT HUP INT TERM
archive="$w/glib-networking-2.90.1.tar.xz"
if [ -n "${GLIB_NETWORKING_SRC:-}" ]; then cp "$GLIB_NETWORKING_SRC" "$archive"; else curl --proto '=https' -fL 'https://download.gnome.org/sources/glib-networking/2.90/glib-networking-2.90.1.tar.xz' -o "$archive"; fi
printf 'ea95636590098355a05e3027579dba1a9a950b05e456b2488ea03d82e4b6c18a  %s\n' "$archive" | sha256sum -c -
tar xf "$archive" -C "$w"; mkdir "$w/pc"
cp "$DUNIT_GIO_TLS_DEPS/system/lib/pkgconfig/"*.pc "$w/pc/"
# Existing local-only GIO metadata omits module installations. Supply the
# actual destination only in this isolated backend build metadata copy.
if ! grep -q '^giomoduledir=' "$w/pc/gio-2.0.pc"; then printf '\ngiomoduledir=${libdir}/gio/modules\n' >> "$w/pc/gio-2.0.pc"; fi
cat > "$w/cross.ini" <<CROSS
[binaries]
c = '$DUNIT_TARGET_CC'
ar = '$DUNIT_TARGET_AR'
strip = '$DUNIT_TARGET_STRIP'
pkg-config = '/usr/bin/pkg-config'
[host_machine]
system = 'dunit'
cpu_family = 'x86_64'
cpu = 'x86_64'
endian = 'little'
[properties]
needs_exe_wrapper = true
sys_root = '$DUNIT_GIO_TLS_DEPS'
pkg_config_libdir = '$w/pc'
CROSS
meson setup "$w/build" "$w/glib-networking-2.90.1" --cross-file "$w/cross.ini" --default-library=static --prefix=/system -Dprefer_static=true -Dgnutls=disabled -Dopenssl=enabled -Dlibproxy=disabled -Dgnome_proxy=disabled -Denvironment_proxy=disabled -Dtests=false --wrap-mode=nodownload
ninja -C "$w/build" -j"${JOBS:-2}" tls/base/libtlsbase.a tls/openssl/libgioopenssl.a
# Ship the complete regular module archive only: upstream extract_all_objects
# embeds the private TLS base objects recursively. Do not ship the thin build
# archive referencing temporary objects, or execute host gio-querymodules.
install -d "$DESTDIR/system/lib/gio/modules" "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/share/licenses/glib-networking"
install -m 644 "$w/build/tls/openssl/libgioopenssl.a" "$DESTDIR/system/lib/gio/modules/libgioopenssl.a"
install -m 644 "$w/glib-networking-2.90.1/COPYING" "$w/glib-networking-2.90.1/LICENSE_EXCEPTION" "$DESTDIR/system/share/licenses/glib-networking/"
cat > "$DESTDIR/system/lib/pkgconfig/gioopenssl.pc" <<'PC'
prefix=/system
libdir=${prefix}/lib
Name: gioopenssl
Description: Native static upstream GIO OpenSSL TLS module
Version: 2.90.1
Requires: gio-2.0 openssl
Libs: -L${libdir}/gio/modules -lgioopenssl
PC
