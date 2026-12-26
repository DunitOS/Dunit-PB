#!/bin/sh
# Native target static Vorbis encoder/decoder and Vorbisfile libraries.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DESTDIR:?set DESTDIR}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
url=https://downloads.xiph.org/releases/vorbis/libvorbis-1.3.7.tar.xz
sha=b33cc4934322bcbf6efcbacf49e3ca01aadbea4114ec9589d1b1e9d20f72954b
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
# Explicit native prefix from the qualified libogg 1.3.6 package.
DUNIT_OGG_PREFIX=$(CDPATH= cd -- "${DUNIT_OGG_PREFIX:-$DUNIT_SYSROOT}" && pwd)
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_HOST_CC
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
[ -r "$DUNIT_OGG_PREFIX/lib/libogg.a" ] && [ -r "$DUNIT_OGG_PREFIX/include/ogg/ogg.h" ]
grep -qx 'Version: 1.3.6' "$DUNIT_OGG_PREFIX/lib/pkgconfig/ogg.pc"
recipe_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src"
if [ -n "${LIBVORBIS_TARBALL:-}" ]; then archive=$LIBVORBIS_TARBALL; else archive=$work/libvorbis.tar.xz; curl --fail --location --silent --show-error "$url" -o "$archive"; fi
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
tar -xJf "$archive" --strip-components=1 -C "$work/src"
git -C "$work/src" apply --check "$recipe_dir/patches/0001-config-sub-dunit.patch"
git -C "$work/src" apply "$recipe_dir/patches/0001-config-sub-dunit.patch"
cat >"$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
chmod 755 "$work/target-cc"
(
 cd "$work/src"
 # Supply only the staged target dependency; never search host pkg-config dirs.
 unset PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
 PKG_CONFIG_LIBDIR="$DUNIT_OGG_PREFIX/lib/pkgconfig" \
 OGG_CFLAGS="-I$DUNIT_OGG_PREFIX/include" OGG_LIBS="$DUNIT_OGG_PREFIX/lib/libogg.a" \
 ./configure --build="$(sh config.guess)" --host=x86_64-unknown-dunit \
   --prefix=/system --disable-shared --enable-static --disable-docs --disable-examples \
   CC="$work/target-cc" AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" \
   CFLAGS='-O2 -ffunction-sections -fdata-sections -U__linux__ -U__linux -Ulinux -U__SSE2_MATH__' \
   LDFLAGS='-static -Wl,--gc-sections'
 make -C lib -j"${JOBS:-2}" libvorbis.la libvorbisenc.la libvorbisfile.la
)
install -d "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/include/vorbis" "$DESTDIR/system/share/licenses/libvorbis"
for name in vorbis vorbisenc vorbisfile; do
 install -m 644 "$work/src/lib/.libs/lib$name.a" "$DESTDIR/system/lib/lib$name.a"
 install -m 644 "$work/src/$name.pc" "$DESTDIR/system/lib/pkgconfig/$name.pc"
done
install -m 644 "$work/src/include/vorbis/codec.h" "$work/src/include/vorbis/vorbisenc.h" "$work/src/include/vorbis/vorbisfile.h" "$DESTDIR/system/include/vorbis/"
install -m 644 "$work/src/COPYING" "$DESTDIR/system/share/licenses/libvorbis/COPYING"
