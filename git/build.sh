#!/bin/sh
# Native local-only Git build. This profile does not install network helpers.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DESTDIR:?set DESTDIR}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
: "${DUNIT_ZLIB_PREFIX:?set DUNIT_ZLIB_PREFIX to the zlib package system prefix}"
rev=dec13ab65fd1479d0d70a320aeac692fd289dcf2
url=https://github.com/git/git.git
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_ZLIB_PREFIX=$(CDPATH= cd -- "$DUNIT_ZLIB_PREFIX" && pwd)
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
DESTDIR=$(realpath -m "$DESTDIR")
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_HOST_CC
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
[ -r "$DUNIT_ZLIB_PREFIX/lib/libz.a" ] && [ -r "$DUNIT_ZLIB_PREFIX/include/zlib.h" ]
recipe_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src"
if [ -n "${GIT_SRC:-}" ]; then upstream=$GIT_SRC; else git clone --no-checkout "$url" "$work/upstream"; upstream=$work/upstream; fi
[ "$(git -C "$upstream" rev-parse --verify "$rev^{commit}")" = "$rev" ]
git -C "$upstream" archive "$rev" | tar -xf - -C "$work/src"
git -C "$work/src" apply --check "$recipe_dir/patches/0001-native-read-open-config.patch"
git -C "$work/src" apply "$recipe_dir/patches/0001-native-read-open-config.patch"
cat >"$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
chmod 755 "$work/target-cc"
(
 cd "$work/src"
 make -j"${JOBS:-2}" git \
   CC="$work/target-cc" AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" \
   uname_S=DunitOS uname_O=DunitOS uname_M=x86_64 \
   CFLAGS='-O2 -ffunction-sections -fdata-sections -DDUNIT_NATIVE_PORT' LDFLAGS='-static -Wl,--gc-sections' \
   prefix=/system bindir=/app gitexecdir=/system/libexec/git-core \
   GIT_VERSION=2.98.0 GIT_BUILT_FROM_COMMIT="$rev" \
   ZLIB_PATH="$DUNIT_ZLIB_PREFIX" \
   NO_RUST=YesPlease NO_REGEX=NeedsStartEnd NO_CURL=YesPlease NO_OPENSSL=YesPlease NO_EXPAT=YesPlease NO_GETTEXT=YesPlease NO_ICONV=YesPlease \
   NO_PTHREADS=YesPlease NO_UNIX_SOCKETS=YesPlease NO_PERL=YesPlease NO_PYTHON=YesPlease NO_TCLTK=YesPlease \
   HAVE_ALLOCA_H=YesPlease HAVE_PATHS_H=YesPlease HAVE_CLOCK_GETTIME=YesPlease HAVE_CLOCK_MONOTONIC=YesPlease \
   CSPRNG_METHOD=getrandom
)
install -d "$DESTDIR/app" "$DESTDIR/system/share/licenses/git"
install -m 755 "$work/src/git" "$DESTDIR/app/git"
install -m 644 "$work/src/COPYING" "$DESTDIR/system/share/licenses/git/COPYING"
install -m 644 "$work/src/LGPL-2.1" "$DESTDIR/system/share/licenses/git/LGPL-2.1"
make -C "$work/src/templates" install prefix=/system DESTDIR="$DESTDIR"
