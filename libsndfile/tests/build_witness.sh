#!/bin/sh
# Rebuild or relink the GPL-2.0-or-later witness with a compatible modified library.
set -eu
: "${DUNIT_SYSROOT:?native sysroot}"
: "${DUNIT_NATIVE_CC:?native compiler wrapper}"
: "${SNDFILE_PREFIX:?staged target prefix, e.g. stage/system}"
: "${OUT:?output ELF path}"
source_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
export DUNIT_SYSROOT DUNIT_NATIVE_CC
export DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
# Keep a relinkable object with the executable and exact source in the receipt.
env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" -std=c99 -O2 -Wall -Wextra -Werror -I "$SNDFILE_PREFIX/include" -c "$source_dir/native_wav.c" -o "$OUT.o"
env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$OUT.o" -L "$SNDFILE_PREFIX/lib" -lsndfile -lm -o "$OUT"
