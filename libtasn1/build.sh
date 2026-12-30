#!/bin/sh
# Build the upstream library only, using Dunit's real cross compiler and CRT.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT to the x86-64 Dunit musl SDK}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
: "${DESTDIR:?set DESTDIR to an isolated staging root}"
recipe=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_HOST_CC
test -x "$DUNIT_SYSROOT/bin/dunit-cc"
test -x "$DUNIT_SYSROOT/bin/x86_64-dunit-ar"
test -x "$DUNIT_NATIVE_CC"
mkdir -p "$DESTDIR"
DESTDIR=$(CDPATH= cd -- "$DESTDIR" && pwd)
if [ -n "${LIBTASN1_TEST_OVERLAY:-}" ]; then
    mkdir -p "$LIBTASN1_TEST_OVERLAY"
    LIBTASN1_TEST_OVERLAY=$(CDPATH= cd -- "$LIBTASN1_TEST_OVERLAY" && pwd)
fi
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
archive="$work/libtasn1.tar.gz"
if [ -n "${LIBTASN1_SRC:-}" ]; then
    cp "$LIBTASN1_SRC" "$archive"
else
    curl --proto '=https' -fL 'https://ftp.gnu.org/gnu/libtasn1/libtasn1-4.21.0.tar.gz' -o "$archive"
fi
printf '%s  %s\n' 1d8a444a223cc5464240777346e125de51d8e6abf0b8bac742ac84609167dc87 "$archive" | sha256sum -c -
mkdir "$work/src" "$work/build"
tar -xzf "$archive" --strip-components=1 -C "$work/src"
patch -d "$work/src" -p1 < "$recipe/patches/config-sub-dunit.patch"
cat > "$work/target-cc" <<'CC'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
CC
chmod 755 "$work/target-cc"
cd "$work/build"
# Separate build and host triplets prevent running a Dunit ELF on the builder.
# No fabricated config.cache, host libraries, target source edits or Linux triplet.
unset CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH
export LC_ALL=C CONFIG_SITE=/dev/null
export PKG_CONFIG_LIBDIR="$DUNIT_SYSROOT/lib/pkgconfig" PKG_CONFIG_SYSROOT_DIR="$DUNIT_SYSROOT"
CC="$work/target-cc" AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" RANLIB=ranlib \
    CFLAGS="-O2 -fPIC -ffile-prefix-map=$work=." \
    "$work/src/configure" --build="$(sh "$work/src/build-aux/config.guess")" \
    --host=x86_64-unknown-dunit --prefix=/system --disable-shared --enable-static \
    --with-pic --enable-cross-guesses=conservative --disable-doc --disable-valgrind-tests
make -j"${JOBS:-2}" -C lib
install -d "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/include" "$DESTDIR/system/share/licenses/libtasn1"
install -m 644 lib/.libs/libtasn1.a "$DESTDIR/system/lib/libtasn1.a"
install -m 644 lib/includes/libtasn1.h "$DESTDIR/system/include/libtasn1.h"
install -m 644 lib/libtasn1.pc "$DESTDIR/system/lib/pkgconfig/libtasn1.pc"
install -m 644 "$work/src/COPYING.LESSERv2" "$work/src/AUTHORS" "$DESTDIR/system/share/licenses/libtasn1/"

# Optional qualification overlay, isolated from the installed library package.
if [ -n "${LIBTASN1_TEST_OVERLAY:-}" ]; then
    app="$LIBTASN1_TEST_OVERLAY/app"
    mkdir -p "$app"
    "$work/target-cc" -O2 -Wall -Wextra -Werror -I"$DESTDIR/system/include" \
        "$recipe/tests/witness.c" "$DESTDIR/system/lib/libtasn1.a" -o "$app/tasn1_witness"
    for test in version Test_strings Test_errors object-id-encoding; do
        # The genuine cross-config.h and real staged library; no edited tests.
        "$work/target-cc" -O2 -I"$work/build" -I"$DESTDIR/system/include" \
            "$work/src/tests/$test.c" "$DESTDIR/system/lib/libtasn1.a" -o "$app/tasn1_$test"
    done
fi
