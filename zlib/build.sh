#!/bin/sh
# Native static zlib library. ZLIB_SRC may name a cached official checkout.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DESTDIR:?set DESTDIR}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
rev=99623ef7097352da7993ba614161fd6a311e046e
url=https://github.com/madler/zlib.git
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_HOST_CC
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src"
if [ -n "${ZLIB_SRC:-}" ]; then upstream=$ZLIB_SRC; else git clone --no-checkout "$url" "$work/upstream"; upstream=$work/upstream; fi
[ "$(git -C "$upstream" rev-parse --verify "$rev^{commit}")" = "$rev" ]
git -C "$upstream" archive "$rev" | tar -xf - -C "$work/src"
cat >"$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
chmod 755 "$work/target-cc"
(cd "$work/src"; CHOST=x86_64-dunit CC="$work/target-cc" AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" RANLIB=ranlib CFLAGS='-O2 -ffunction-sections -fdata-sections' ./configure --static --prefix=/system; make -j"${JOBS:-2}" libz.a)
install -d "$DESTDIR/system/lib" "$DESTDIR/system/include" "$DESTDIR/system/share/licenses/zlib" "$DESTDIR/system/lib/pkgconfig"
install -m 644 "$work/src/libz.a" "$DESTDIR/system/lib/libz.a"
install -m 644 "$work/src/zlib.h" "$work/src/zconf.h" "$DESTDIR/system/include/"
install -m 644 "$work/src/zlib.pc" "$DESTDIR/system/lib/pkgconfig/"
install -m 644 "$work/src/LICENSE" "$DESTDIR/system/share/licenses/zlib/LICENSE"
