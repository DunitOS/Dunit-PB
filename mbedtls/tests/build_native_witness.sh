#!/bin/sh
# Private witness executables, not normal runtime commands in the library package.
set -eu
: "${DUNIT_SYSROOT:?}"
: "${DUNIT_NATIVE_CC:?}"
: "${MBEDTLS_SRC_ARCHIVE:?}"
: "${MBEDTLS_PREFIX:?the installed target prefix ending in /system}"
: "${WITNESS_DIR:?an isolated overlay directory}"
expected=392215e5e4846df04e2f4c4516079303bd73edde837d8f3e68fb4d4d7ddf0126
printf '%s  %s\n' "$expected" "$MBEDTLS_SRC_ARCHIVE" | sha256sum -c -
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
MBEDTLS_PREFIX=$(CDPATH= cd -- "$MBEDTLS_PREFIX" && pwd)
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_HOST_CC
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir -p "$WITNESS_DIR/app" "$WITNESS_DIR/data"
tar -xOf "$MBEDTLS_SRC_ARCHIVE" mbedtls-4.1.2/programs/test/selftest.c > "$work/selftest.c"
compile() {
    src=$1 out=$2
    env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" \
        -O2 -ffunction-sections -fdata-sections -I"$MBEDTLS_PREFIX/include" "$src" \
        -L"$MBEDTLS_PREFIX/lib" -lmbedtls -lmbedx509 -ltfpsacrypto -Wl,--gc-sections -o "$out"
}
compile "$work/selftest.c" "$WITNESS_DIR/app/mbedtls_selftest"
compile "$here/native_platform.c" "$WITNESS_DIR/app/mbedtls_native_platform"
"$here/make_local_certificates.sh" "$WITNESS_DIR/data"
