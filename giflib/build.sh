#!/bin/sh
# Build official upstream static GIF library target only, with native Dunit musl.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
: "${DESTDIR:?set DESTDIR}"
sha=b65b66b99f0424b93525f987386f22fc5efb9da2bfc92ad4a532249aaffbab0e
url=https://download.sourceforge.net/giflib/giflib-6.1.3.tar.gz
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_HOST_CC
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src"
if [ -n "${GIFLIB_SRC:-}" ]; then
    cp -- "$GIFLIB_SRC" "$work/upstream.tar.gz"
else
    curl --proto '=https' -fL "$url" -o "$work/upstream.tar.gz"
fi
printf '%s  %s\n' "$sha" "$work/upstream.tar.gz" | sha256sum -c -
tar -xzf "$work/upstream.tar.gz" --strip-components=1 -C "$work/src"
cat > "$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
chmod 755 "$work/target-cc"
# Upstream static library only; default portable reallocarray implementation,
# no host image libraries, optional utility binaries or shared libraries.
make -C "$work/src" -j"${JOBS:-2}" CC="$work/target-cc" \
    AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" \
    CFLAGS='-std=gnu99 -Wall -O2 -ffunction-sections -fdata-sections' libgif.a
install -d "$DESTDIR/system/lib" "$DESTDIR/system/include" "$DESTDIR/system/share/licenses/giflib"
install -m 644 "$work/src/libgif.a" "$DESTDIR/system/lib/libgif.a"
install -m 644 "$work/src/gif_lib.h" "$DESTDIR/system/include/"
licenses="$DESTDIR/system/share/licenses/giflib"
install -m 644 "$work/src/COPYING" "$licenses/"
# Upstream SPDX copyright lines, including the portable reallocarray code.
(cd "$work/src"; grep -iE 'SPDX-File-?Copyright|Copyright \(C\)' dgif_lib.c egif_lib.c gifalloc.c gif_err.c gif_font.c gif_hash.c openbsd-reallocarray.c quantize.c gif_lib.h gif_hash.h gif_lib_private.h) > "$licenses/COPYRIGHTS.TXT"
