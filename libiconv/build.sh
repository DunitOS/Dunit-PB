#!/bin/sh
# Build only GNU libiconv, using its shipped configure and native musl SDK.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT to the native Dunit musl SDK}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
: "${DESTDIR:?set DESTDIR to an isolated package staging root}"
version=1.19.1
sha=9a06844846d664d7122161700c10a64480d7c7bcead3091925a785b38c91edab
url=https://ftp.gnu.org/pub/gnu/libiconv/libiconv-$version.tar.gz
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
mkdir -p "$DESTDIR"; DESTDIR=$(CDPATH= cd -- "$DESTDIR" && pwd)
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_HOST_CC
cc=$DUNIT_SYSROOT/bin/dunit-cc
ar=$DUNIT_SYSROOT/bin/x86_64-dunit-ar
[ -x "$cc" ] && [ -x "$ar" ] && [ -x "$DUNIT_NATIVE_CC" ]
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
archive=$work/libiconv-$version.tar.gz
if [ -n "${LIBICONV_SOURCE_ARCHIVE:-}" ]; then
    cp -- "$LIBICONV_SOURCE_ARCHIVE" "$archive"
else
    curl --fail --location --proto '=https' --tlsv1.2 "$url" -o "$archive"
fi
printf '%s  %s\n' "$sha" "$archive" | sha256sum --check --strict
tar -xzf "$archive" -C "$work"
cat > "$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@" -x none
WRAPPER
chmod 755 "$work/target-cc"
cd "$work/libiconv-$version"
# GNU config.sub does not name Dunit; the musl cross tuple selects the normal
# POSIX source branch. Compile/link probes use the Dunit SDK exclusively;
# configure must not execute target ELFs on the host. No feature result is faked.
CC="$work/target-cc" AR="$ar" RANLIB=ranlib \
 CFLAGS="-O2 -ffunction-sections -fdata-sections -ffile-prefix-map=$work/libiconv-$version=/usr/src/libiconv-$version" \
 LDFLAGS='-static -Wl,--gc-sections' \
 ./configure --build="$(build-aux/config.guess)" --host=x86_64-pc-linux-musl --prefix=/system \
 --enable-static --disable-shared --disable-nls --disable-relocatable
make -j"${JOBS:-2}" lib/localcharset.h
make -C lib -j"${JOBS:-2}" all
# The installed header uses GNU's libiconv_* namespace; no musl iconv shim or
# replacement in the SDK. No host .la path is exported to package consumers.
install -d "$DESTDIR/system/lib" "$DESTDIR/system/include" "$DESTDIR/system/share/licenses/libiconv"
install -m 644 lib/.libs/libiconv.a "$DESTDIR/system/lib/libiconv.a"
install -m 644 include/iconv.h.inst "$DESTDIR/system/include/iconv.h"
install -m 644 COPYING.LIB AUTHORS "$DESTDIR/system/share/licenses/libiconv/"
# The archive incorporates upstream libcharset's localcharset.o; retain its
# original notices separately from the top-level LGPL-2.1 license text.
install -m 644 libcharset/COPYING.LIB "$DESTDIR/system/share/licenses/libiconv/COPYING.LIB.libcharset"
install -m 644 libcharset/AUTHORS "$DESTDIR/system/share/licenses/libiconv/AUTHORS.libcharset"
