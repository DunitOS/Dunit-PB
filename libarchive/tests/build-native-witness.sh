#!/bin/sh
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC}"
: "${ZLIB_ROOT:?set ZLIB_ROOT}"
: "${DESTDIR:?set DESTDIR}"
: "${WITNESS:?set WITNESS}"
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DESTDIR=$(CDPATH= cd -- "$DESTDIR" && pwd)
ZLIB_ROOT=$(CDPATH= cd -- "$ZLIB_ROOT" && pwd)
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_HOST_CC
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" -O2 -Wall \
  -ffunction-sections -fdata-sections -I"$DESTDIR/system/include" \
  -I"$ZLIB_ROOT/system/include" "$root/native_witness.c" \
  "$DESTDIR/system/lib/libarchive.a" "$ZLIB_ROOT/system/lib/libz.a" \
  -Wl,--gc-sections -o "$WITNESS"
