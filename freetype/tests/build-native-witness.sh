#!/bin/sh
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC}"
: "${DUNIT_ZLIB_PREFIX:?set DUNIT_ZLIB_PREFIX}"
: "${DESTDIR:?set DESTDIR to installed FreeType package staging root}"
: "${WITNESS:?set WITNESS to an output path}"
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DESTDIR=$(CDPATH= cd -- "$DESTDIR" && pwd)
DUNIT_ZLIB_PREFIX=$(CDPATH= cd -- "$DUNIT_ZLIB_PREFIX" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_HOST_CC
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" \
    -O2 -Wall -Wextra -ffunction-sections -fdata-sections -I"$DESTDIR/system/include/freetype2" \
    -I"$DUNIT_ZLIB_PREFIX/include" "$root/native_witness.c" "$DESTDIR/system/lib/libfreetype.a" \
    "$DUNIT_ZLIB_PREFIX/lib/libz.a" -lm -Wl,--gc-sections -o "$WITNESS"
