#!/bin/sh
# Native target static Ogg container library, not an audio/video codec.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DESTDIR:?set DESTDIR}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
url=https://downloads.xiph.org/releases/ogg/libogg-1.3.6.tar.gz
sha=83e6704730683d004d20e21b8f7f55dcb3383cdf84c0daedf30bde175f774638
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_HOST_CC
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
recipe_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src"
if [ -n "${LIBOGG_TARBALL:-}" ]; then archive=$LIBOGG_TARBALL; else archive=$work/libogg.tar.gz; curl --fail --location --silent --show-error "$url" -o "$archive"; fi
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
tar -xzf "$archive" --strip-components=1 -C "$work/src"
git -C "$work/src" apply --check "$recipe_dir/patches/0001-config-sub-dunit.patch"
git -C "$work/src" apply "$recipe_dir/patches/0001-config-sub-dunit.patch"
cat >"$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
chmod 755 "$work/target-cc"
(
 cd "$work/src"
 ./configure --build="$(sh config.guess)" --host=x86_64-unknown-dunit \
   --prefix=/system --disable-shared --enable-static --enable-crc \
   CC="$work/target-cc" AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" \
   CFLAGS='-O2 -ffunction-sections -fdata-sections -U__linux__ -U__linux -Ulinux' \
   LDFLAGS='-static -Wl,--gc-sections'
 make -C src -j"${JOBS:-2}" libogg.la
)
install -d "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/include/ogg" "$DESTDIR/system/share/licenses/libogg"
install -m 644 "$work/src/src/.libs/libogg.a" "$DESTDIR/system/lib/libogg.a"
install -m 644 "$work/src/include/ogg/ogg.h" "$work/src/include/ogg/os_types.h" "$work/src/include/ogg/config_types.h" "$DESTDIR/system/include/ogg/"
install -m 644 "$work/src/ogg.pc" "$DESTDIR/system/lib/pkgconfig/ogg.pc"
install -m 644 "$work/src/COPYING" "$DESTDIR/system/share/licenses/libogg/COPYING"
