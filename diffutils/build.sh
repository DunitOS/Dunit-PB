#!/bin/sh
# Native target cross-build: never execute guest probes on the build host.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DESTDIR:?set DESTDIR}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
url=https://ftp.gnu.org/gnu/diffutils/diffutils-3.12.tar.xz
sha=7c8b7f9fc8609141fdea9cece85249d308624391ff61dedaf528fcb337727dfd
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_HOST_CC
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
recipe_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src"
if [ -n "${DIFFUTILS_TARBALL:-}" ]; then archive=$DIFFUTILS_TARBALL; else archive=$work/diffutils.tar.xz; curl --fail --location --silent --show-error "$url" -o "$archive"; fi
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
tar -xJf "$archive" --strip-components=1 -C "$work/src"
git -C "$work/src" apply --check "$recipe_dir/patches/0001-config-sub-dunit.patch"
git -C "$work/src" apply "$recipe_dir/patches/0001-config-sub-dunit.patch"
git -C "$work/src" apply --check "$recipe_dir/patches/0002-native-file-identity-read-open.patch"
git -C "$work/src" apply "$recipe_dir/patches/0002-native-file-identity-read-open.patch"
cat >"$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
chmod 755 "$work/target-cc"
(
 cd "$work/src"
 # Conservative cache entry selects gnulib replacement; the upstream locale
 # test otherwise attempts to run a target binary during a cross build.
 gl_cv_func_strcasecmp_works=no ./configure --build="$(sh build-aux/config.guess)" --host=x86_64-unknown-dunit \
   --prefix=/system --bindir=/app --disable-nls --disable-rpath --disable-threads \
   --enable-cross-guesses=conservative --without-libsigsegv-prefix \
   CC="$work/target-cc" AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" \
   CFLAGS='-O2 -ffunction-sections -fdata-sections -DDUNIT_NATIVE_PORT -U__linux__ -U__linux -Ulinux' LDFLAGS='-static -Wl,--gc-sections'
 make -C lib -j"${JOBS:-2}"
 make -C src -j"${JOBS:-2}" cmp diff
)
install -d "$DESTDIR/app" "$DESTDIR/system/share/licenses/diffutils"
install -m 755 "$work/src/src/diff" "$work/src/src/cmp" "$DESTDIR/app/"
install -m 644 "$work/src/COPYING" "$DESTDIR/system/share/licenses/diffutils/COPYING"
