#!/bin/sh
set -eu
: "${DUNIT_SYSROOT:?native sysroot}"
: "${DUNIT_NATIVE_CC:?native compiler wrapper}"
: "${NCURSES_PREFIX:?staged target prefix, e.g. stage/system}"
: "${OUT:?output ELF path}"
source_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
export DUNIT_SYSROOT DUNIT_NATIVE_CC
export DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
# Match the installed tinfo.pc include paths; link standalone tinfo only.
env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" -std=c99 -O2 -Wall -Wextra -Werror -I "$NCURSES_PREFIX/include/ncursesw" -I "$NCURSES_PREFIX/include" "$source_dir/native_terminfo.c" -L "$NCURSES_PREFIX/lib" -ltinfo -o "$OUT"
