#!/bin/sh
# Build original Jansson C library only; retain upstream dtoa and urandom.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT to the native Dunit musl SDK}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
: "${DESTDIR:?set DESTDIR to an isolated package staging root}"
version=2.15.1
sha=0c7114dc0b2d22a670724a1f95922029d7077c19dbf79a584cb8084d2f267f2f
url=https://github.com/akheron/jansson/releases/download/v$version/jansson-$version.tar.gz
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
archive=$work/jansson-$version.tar.gz
if [ -n "${JANSSON_SOURCE_ARCHIVE:-}" ]; then
    cp -- "$JANSSON_SOURCE_ARCHIVE" "$archive"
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
cd "$work/jansson-$version"
# GNU config.sub does not know Dunit: the musl cross tuple selects the normal
# POSIX source branch. Actual feature probes compile/link with Dunit SDK;
# configure never runs target ELFs. Only the C library is produced.
CC="$work/target-cc" CXX=false AR="$ar" RANLIB=ranlib \
 CFLAGS="-O2 -ffunction-sections -fdata-sections -U__linux__ -U__linux -Ulinux -ffile-prefix-map=$work/jansson-$version=/usr/src/jansson-$version" \
 LDFLAGS='-static -Wl,--gc-sections' \
 ./configure --build="$(sh config.guess)" --host=x86_64-pc-linux-musl --prefix=/system \
 --enable-static --disable-shared --disable-Bsymbolic --enable-urandom --enable-dtoa
# Never force configure feature results or disable the upstream random seed.
# Retain real urandom I/O and standard floating-point serialization.
for feature in USE_URANDOM DTOA_ENABLED HAVE_OPEN HAVE_READ HAVE_CLOSE; do
    grep -Fx "#define $feature 1" jansson_private_config.h
 done
make -C src -j"${JOBS:-2}" libjansson.la
install -d "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/include" "$DESTDIR/system/share/licenses/jansson"
install -m 644 src/.libs/libjansson.a "$DESTDIR/system/lib/libjansson.a"
install -m 644 src/jansson.h src/jansson_config.h "$DESTDIR/system/include/"
install -m 644 jansson.pc "$DESTDIR/system/lib/pkgconfig/jansson.pc"
install -m 644 LICENSE "$DESTDIR/system/share/licenses/jansson/LICENSE"
