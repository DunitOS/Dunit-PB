#!/bin/sh
# Build the maintained upstream release using the DunitOS musl SDK.
# HTTP and separately qualified HTTPS profiles, with explicit target TLS prefix.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT to the native Dunit musl SDK}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
: "${DESTDIR:?set DESTDIR to an isolated package staging root}"
recipe=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
version=8.24.0
sha=fc2186817a3966cc99567da5d7284bcd5ed0538d654a634f666ebeeeebe4b174
url=https://curl.se/download/curl-$version.tar.xz
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
mkdir -p "$DESTDIR"
DESTDIR=$(CDPATH= cd -- "$DESTDIR" && pwd)
export DUNIT_SYSROOT DUNIT_NATIVE_CC
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_HOST_CC
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
[ -r "$DUNIT_SYSROOT/lib/libdunit_posix_sockets.a" ]
[ -r "$DUNIT_SYSROOT/include/dunit/posix-sockets.h" ]
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
archive=$work/curl-$version.tar.xz
if [ -n "${CURL_SOURCE_ARCHIVE:-}" ]; then
    cp -- "$CURL_SOURCE_ARCHIVE" "$archive"
else
    curl --fail --location --proto '=https' --tlsv1.2 "$url" -o "$archive"
fi
printf '%s  %s\n' "$sha" "$archive" | sha256sum --check --strict
tar -xJf "$archive" -C "$work"
patch --batch --forward -p1 --directory "$work/curl-$version" < "$recipe/dunit-native.patch"
install -m 644 "$recipe/dunit_net_bootstrap.h" "$work/curl-$version/src/dunit_net_bootstrap.h"
mkdir -p "$work/obj" "$work/empty-pc"
cat > "$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
chmod 755 "$work/target-cc"
# Do not discover host libraries by pkg-config, or execute target probes on host.
export PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$work/empty-pc"
if [ -n "${CURL_TLS_PREFIX:-}" ]; then
    prefix=$(CDPATH= cd -- "$CURL_TLS_PREFIX" && pwd)
    [ -r "$prefix/lib/libmbedtls.a" ] && [ -r "$prefix/lib/libmbedcrypto.a" ] && [ -r "$prefix/lib/libmbedx509.a" ]
    export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig" PKG_CONFIG_SYSROOT_DIR="$(dirname -- "$prefix")"
    set -- "--with-mbedtls=$prefix" --with-ca-bundle=/system/etc/ssl/certs/ca-bundle.crt --without-ca-path
elif [ "${CURL_HTTP_ONLY:-0}" = 1 ]; then
    set -- --without-ssl
else
    echo 'curl: set CURL_TLS_PREFIX to the prepared Mbed TLS installation; HTTP-only proof is explicit CURL_HTTP_ONLY=1' >&2
    exit 2
fi
export CC="$work/target-cc" AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" RANLIB=ranlib
export CPPFLAGS='-DDUNIT_NATIVE_TOOL=1'
export CFLAGS='-O2 -ffunction-sections -fdata-sections' LDFLAGS='-static -Wl,--gc-sections'
export LIBS='-ldunit_posix_sockets'
# Dunit musl exports unsupported Linux entry points as ENOSYS. Link-only
# configure probes cannot distinguish them. Existing Dunit pipe2 is the real
# wakeup primitive; no fake eventfd or uid is installed.
export ac_cv_func_eventfd=no ac_cv_func_geteuid=no curl_disallow_alarm=yes
cd "$work/obj"
# The standard musl host tuple activates configure cross mode; native Dunit
# syscall translation comes exclusively from the prepared target sysroot.
"$work/curl-$version/configure" \
    --build="$("$work/curl-$version/config.guess")" --host=x86_64-unknown-linux-musl \
    --prefix=/system --bindir=/app --disable-shared --enable-static \
    "$@" --disable-ftp --disable-ldap --disable-ldaps --disable-rtsp \
    --disable-dict --disable-telnet --disable-tftp --disable-pop3 --disable-imap \
    --disable-smtp --disable-gopher --disable-mqtt --disable-websockets --disable-ipfs \
    --disable-unix-sockets --disable-threaded-resolver --disable-ares \
    --without-zlib --without-brotli --without-zstd --without-libpsl --without-libidn2 \
    --without-nghttp2 --without-ngtcp2 --without-nghttp3 \
    --disable-manual --disable-docs --disable-libcurl-option
make -j"${JOBS:-2}" V=0
install -d "$DESTDIR/app" "$DESTDIR/system/share/licenses/curl" "$DESTDIR/system/lib" "$DESTDIR/system/include/curl"
install -m 644 lib/.libs/libcurl.a "$DESTDIR/system/lib/libcurl.a"
install -m 644 "$work/curl-$version"/include/curl/*.h "$DESTDIR/system/include/curl/"
# Record target development link closure; don't ship host/staging paths in a .pc file.
if [ -n "${CURL_TLS_PREFIX:-}" ]; then
    private='-lmbedtls -lmbedx509 -lmbedcrypto -ldunit_posix_sockets'
else
    private='-ldunit_posix_sockets'
fi
install -d "$DESTDIR/system/lib/pkgconfig"
cat > "$DESTDIR/system/lib/pkgconfig/libcurl.pc" <<PC
prefix=/system
exec_prefix=\${prefix}
libdir=\${prefix}/lib
includedir=\${prefix}/include
Name: libcurl
Description: Library to transfer files with HTTP
Version: $version
Libs: -L\${libdir} -lcurl
Libs.private: $private
Cflags: -I\${includedir}
PC
install -m 755 src/curl "$DESTDIR/app/curl"
install -m 644 "$work/curl-$version/COPYING" "$DESTDIR/system/share/licenses/curl/COPYING"
