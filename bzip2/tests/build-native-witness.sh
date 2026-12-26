#!/bin/sh
# Link actual native proof against the staged target library, not the host.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC}"
: "${DESTDIR:?set DESTDIR to the staged bzip2 package root}"
: "${WITNESS:?set WITNESS to an output path}"
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DESTDIR=$(CDPATH= cd -- "$DESTDIR" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_HOST_CC
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" \
    -O2 -Wall -ffunction-sections -fdata-sections -I"$DESTDIR/system/include" \
    "$root/native_witness.c" "$DESTDIR/system/lib/libbz2.a" -Wl,--gc-sections -o "$WITNESS"
