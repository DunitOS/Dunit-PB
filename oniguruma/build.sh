#!/bin/sh
# Build the original upstream interpreted regex library only. No tests/fuzzers.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT to the native Dunit musl SDK}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
: "${DESTDIR:?set DESTDIR to an isolated package staging root}"
version=6.9.10
sha=2a5cfc5ae259e4e97f86b68dfffc152cdaffe94e2060b770cb827238d769fc05
url=https://github.com/kkos/oniguruma/releases/download/v$version/onig-$version.tar.gz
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
archive=$work/onig-$version.tar.gz
if [ -n "${ONIGURUMA_SOURCE_ARCHIVE:-}" ]; then
    cp -- "$ONIGURUMA_SOURCE_ARCHIVE" "$archive"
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
cd "$work/onig-$version"
# GNU config.sub does not know Dunit: the musl cross tuple selects the normal
# POSIX source branch. Actual feature probes compile/link with the Dunit SDK,
# not the Linux host's headers or runtime; the host never runs target ELFs.
CC="$work/target-cc" AR="$ar" RANLIB=ranlib \
 CFLAGS="-O2 -ffunction-sections -fdata-sections -U__linux__ -U__linux -Ulinux -ffile-prefix-map=$work/onig-$version=/usr/src/onig-$version" \
 LDFLAGS='-static -Wl,--gc-sections' \
 ./configure --build="$(sh config.guess)" --host=x86_64-pc-linux-musl --prefix=/system \
 --enable-static --disable-shared --disable-posix-api --disable-binary-compatible-posix-api
# Upstream AC_ARG_WITH appends statistics flags when the option is supplied,
# even as --without-statistics. Omit the option for the genuine default-off.
make -C src -j"${JOBS:-2}" libonig.la
make oniguruma.pc
install -d "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/include" "$DESTDIR/system/share/licenses/oniguruma"
install -m 644 src/.libs/libonig.a "$DESTDIR/system/lib/libonig.a"
install -m 644 src/oniguruma.h src/oniggnu.h "$DESTDIR/system/include/"
install -m 644 oniguruma.pc "$DESTDIR/system/lib/pkgconfig/oniguruma.pc"
install -m 644 COPYING AUTHORS "$DESTDIR/system/share/licenses/oniguruma/"
