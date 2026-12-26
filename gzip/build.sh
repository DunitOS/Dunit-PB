#!/bin/sh
# Native target static gzip stream profile.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DESTDIR:?set DESTDIR}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
url=https://ftp.gnu.org/gnu/gzip/gzip-1.15.tar.xz
sha=9aa0cc780dec156b8282844833b342ab7cb08c25d2cd9a1869cdd0df31deff48
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_HOST_CC
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
recipe_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src"
if [ -n "${GZIP_TARBALL:-}" ]; then archive=$GZIP_TARBALL; else archive=$work/gzip.tar.xz; curl --fail --location --silent --show-error "$url" -o "$archive"; fi
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
tar -xJf "$archive" --strip-components=1 -C "$work/src"
for p in "$recipe_dir/patches/"*.patch; do
 git -C "$work/src" apply --check "$p"
 git -C "$work/src" apply "$p"
done
cat >"$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
chmod 755 "$work/target-cc"
(
 cd "$work/src"
 ./configure --build="$(sh build-aux/config.guess)" --host=x86_64-unknown-dunit \
   --prefix=/system --bindir=/app --enable-cross-guesses=conservative \
   CC="$work/target-cc" AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" \
   CFLAGS='-O2 -ffunction-sections -fdata-sections -DDUNIT_NATIVE_PORT -U__linux__ -U__linux -Ulinux' \
   LDFLAGS='-static -Wl,--gc-sections'
 make -C lib -j"${JOBS:-2}"
 make version.c version.h
 make -j"${JOBS:-2}" gzip
)
install -d "$DESTDIR/app" "$DESTDIR/system/share/licenses/gzip"
install -m 755 "$work/src/gzip" "$DESTDIR/app/gzip"
install -m 644 "$work/src/COPYING" "$DESTDIR/system/share/licenses/gzip/COPYING"
