#!/bin/sh
# Native target static single-thread profile. Use the actual Dunit musl SDK.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DESTDIR:?set DESTDIR}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
url=https://github.com/tukaani-project/xz/releases/download/v5.8.5/xz-5.8.5.tar.xz
sha=753b33d20371fc0765e202763ef7771000b255fcb0b73951cf8c2baa86be47d2
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_HOST_CC
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
recipe_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src"
if [ -n "${XZ_TARBALL:-}" ]; then archive=$XZ_TARBALL; else archive=$work/xz.tar.xz; curl --fail --location --silent --show-error "$url" -o "$archive"; fi
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
tar -xJf "$archive" --strip-components=1 -C "$work/src"
git -C "$work/src" apply --check "$recipe_dir/patches/0001-config-sub-dunit.patch"
git -C "$work/src" apply "$recipe_dir/patches/0001-config-sub-dunit.patch"
git -C "$work/src" apply --check "$recipe_dir/patches/0002-native-stdout-only-guard.patch"
git -C "$work/src" apply "$recipe_dir/patches/0002-native-stdout-only-guard.patch"
cat >"$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
chmod 755 "$work/target-cc"
(
 cd "$work/src"
 ./configure --build="$(sh build-aux/config.guess)" --host=x86_64-unknown-dunit \
   --prefix=/system --bindir=/app --disable-shared --enable-static \
   --enable-threads=no --enable-assume-ram=128 --disable-assembler --disable-clmul-crc \
   --disable-nls --disable-rpath --disable-scripts --disable-doc --disable-lzma-links \
   --disable-xzdec --disable-lzmadec --disable-lzmainfo --enable-sandbox=auto \
   CC="$work/target-cc" AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" \
   CFLAGS='-O2 -ffunction-sections -fdata-sections -DDUNIT_NATIVE_PORT -U__linux__ -U__linux -Ulinux' \
   LDFLAGS='-static -Wl,--gc-sections'
 make -C lib -j"${JOBS:-2}"
 make -C src/liblzma -j"${JOBS:-2}"
 make -C src/xz -j"${JOBS:-2}"
)
install -d "$DESTDIR/app" "$DESTDIR/system/lib" "$DESTDIR/system/include/lzma" "$DESTDIR/system/share/licenses/xz"
install -m 755 "$work/src/src/xz/xz" "$DESTDIR/app/xz"
install -m 644 "$work/src/src/liblzma/.libs/liblzma.a" "$DESTDIR/system/lib/liblzma.a"
install -m 644 "$work/src/src/liblzma/api/lzma.h" "$DESTDIR/system/include/lzma.h"
install -m 644 "$work/src/src/liblzma/api/lzma/"*.h "$DESTDIR/system/include/lzma/"
for f in COPYING COPYING.0BSD COPYING.GPLv2 COPYING.GPLv3 COPYING.LGPLv2.1; do
 install -m 644 "$work/src/$f" "$DESTDIR/system/share/licenses/xz/$f"
done
