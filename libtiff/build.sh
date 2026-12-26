#!/bin/sh
# Build official upstream static libtiff narrow C profile with native zlib.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
: "${DUNIT_ZLIB_PREFIX:?set DUNIT_ZLIB_PREFIX to the qualified zlib system prefix}"
: "${DESTDIR:?set DESTDIR}"
sha=672bd7d10aee4606171afb864f3570b83340f6a33e2c186dc0512f7145ffdf6a
url=https://download.osgeo.org/libtiff/tiff-4.7.2.tar.gz
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_ZLIB_PREFIX=$(CDPATH= cd -- "$DUNIT_ZLIB_PREFIX" && pwd)
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_ZLIB_PREFIX DUNIT_HOST_CC
# Upstream tif_predict.c uses x86_64 baseline SSE2 compiler intrinsics.
# The native compiler wrapper excludes default includes; add only its matching
# compiler resource headers, not any host C library or generic include path.
resource=$("$DUNIT_HOST_CC" -print-file-name=include)
resource=$(realpath "$resource")
[ -f "$resource/emmintrin.h" ]
case "$resource" in /usr/include|/usr/include/*|/usr/local/include|/usr/local/include/*) echo "Invalid compiler resource directory" >&2; exit 1 ;; esac
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
(cd "$DUNIT_ZLIB_PREFIX"; sha256sum -c - <<'ZLIB'
16eb40b0363fbf80da187a3a8b937e664e88a0ec345ec73c38612c8689828209  lib/libz.a
2c404dcaa08709c2a129aea18f3dad4fb5acc5cb52ef12b6223bf8e78c195801  include/zlib.h
7e5944546a1bdd0b1a447e7fea51c9b808b6db8de9aaa22787de8c09f40e8f2d  include/zconf.h
ZLIB
)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src" "$work/pkgconfig-empty"
if [ -n "${LIBTIFF_SRC:-}" ]; then
    cp -- "$LIBTIFF_SRC" "$work/upstream.tar.gz"
else
    curl --proto '=https' -fL "$url" -o "$work/upstream.tar.gz"
fi
printf '%s  %s\n' "$sha" "$work/upstream.tar.gz" | sha256sum -c -
tar -xzf "$work/upstream.tar.gz" --strip-components=1 -C "$work/src"
cat > "$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
chmod 755 "$work/target-cc"
# Cross mode, no native target probe execution on the Linux host. Explicit
# qualified native zlib library/header search; no host pkg-config fallback.
# Retain required basic uncompressed and Deflate profile only. C++ streams,
# tools, alternate codecs and docs/tests not built.
(cd "$work/src"; \
 CC="$work/target-cc" AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" RANLIB=ranlib \
 CFLAGS="-O2 -ffunction-sections -fdata-sections -isystem $resource" PKG_CONFIG_LIBDIR="$work/pkgconfig-empty" PKG_CONFIG_PATH= \
 ./configure --build="$(./config/config.guess)" --host=x86_64-unknown-linux-musl --prefix=/system \
 --disable-shared --enable-static --disable-cxx --disable-tools --disable-tests --disable-contrib --disable-docs \
 --disable-opengl --enable-zlib --with-zlib-include-dir="$DUNIT_ZLIB_PREFIX/include" --with-zlib-lib-dir="$DUNIT_ZLIB_PREFIX/lib" \
 --disable-ccitt --disable-packbits --disable-lzw --disable-thunder --disable-next --disable-logluv --disable-mdi --disable-pixarlog \
 --disable-libdeflate --disable-jpeg --disable-old-jpeg --disable-jbig --disable-lerc --disable-lzma --disable-zstd --disable-webp)
make -C "$work/src/libtiff" -j"${JOBS:-2}" V=1 libtiff.la
cfg="$work/src/libtiff/tiffconf.h"
grep -Eq '^#define ZIP_SUPPORT([[:space:]]|$)' "$cfg"
if grep -E '^#define (CCITT|PACKBITS|LZW|THUNDER|NEXT|LOGLUV|MDI|PIXARLOG|LIBDEFLATE|JPEG|OJPEG|JBIG|LERC|LZMA|ZSTD|WEBP)_SUPPORT([[:space:]]|$)' "$cfg"; then
    echo 'Unexpected optional TIFF codec enabled' >&2; exit 1
fi
echo 'Generated TIFF config: exact external zlib Deflate codec; other optional codecs disabled'
install -d "$DESTDIR/system/lib" "$DESTDIR/system/include" "$DESTDIR/system/share/licenses/libtiff"
install -m 644 "$work/src/libtiff/.libs/libtiff.a" "$DESTDIR/system/lib/"
install -m 644 "$work/src/libtiff/tiff.h" "$work/src/libtiff/tiffio.h" "$work/src/libtiff/tiffvers.h" "$work/src/libtiff/tiffconf.h" "$DESTDIR/system/include/"
install -m 644 "$work/src/LICENSE.md" "$DESTDIR/system/share/licenses/libtiff/"
