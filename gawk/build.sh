#!/bin/sh
# Native target static GNU awk local-data profile.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DESTDIR:?set DESTDIR}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
url=https://ftp.gnu.org/gnu/gawk/gawk-5.4.2.tar.xz
sha=b95e4909533b5f988c6b5e5539b3b3ddf76e7d7df02ca2e5b5b7d6f62db78e6a
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_HOST_CC
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
recipe_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src"
if [ -n "${GAWK_TARBALL:-}" ]; then archive=$GAWK_TARBALL; else archive=$work/gawk.tar.xz; curl --fail --location --silent --show-error "$url" -o "$archive"; fi
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
tar -xJf "$archive" --strip-components=1 -C "$work/src"
for p in "$recipe_dir/patches/"*.patch; do
 git -C "$work/src" apply --check "$p"
 git -C "$work/src" apply "$p"
done
# Upstream ships the generated parser. Patch grammar AND generated C;
# no host yacc/Bison regeneration is needed for this small local change.
touch "$work/src/awkgram.c"
cat >"$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
chmod 755 "$work/target-cc"
(
 cd "$work/src"
 # Compile out unqualified sockets in this package profile. Do not invent
 # successful host or native feature probes.
 ac_cv_func_connect=no ac_cv_lib_socket_connect=no \
 ./configure --build="$(sh build-aux/config.guess)" --host=x86_64-unknown-dunit \
   --prefix=/system --bindir=/app --disable-nls --disable-rpath \
   --disable-extensions --disable-pma --disable-mpfr \
   CC="$work/target-cc" AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" \
   CFLAGS='-O2 -ffunction-sections -fdata-sections -DDUNIT_NATIVE_PORT -U__linux__ -U__linux -Ulinux' \
   LDFLAGS='-static -Wl,--gc-sections'
 make -C support -j"${JOBS:-2}"
 make -j"${JOBS:-2}" gawk
)
install -d "$DESTDIR/app" "$DESTDIR/system/share/licenses/gawk"
install -m 755 "$work/src/gawk" "$DESTDIR/app/gawk"
install -m 644 "$work/src/COPYING" "$DESTDIR/system/share/licenses/gawk/COPYING"
