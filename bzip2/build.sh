#!/bin/sh
# Build upstream bzip2 and libbz2 with the native Dunit musl target wrapper.
# BZIP2_SRC may name the cached exact official release archive.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
: "${DESTDIR:?set DESTDIR}"
sha=ab5a03176ee106d3f0fa90e381da478ddae405918153cca248e682cd0c4a2269
url=https://sourceware.org/pub/bzip2/bzip2-1.0.8.tar.gz
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_HOST_CC
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src"
if [ -n "${BZIP2_SRC:-}" ]; then
    cp -- "$BZIP2_SRC" "$work/upstream.tar.gz"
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
# Upstream's `all` target runs host-side commands on target binaries; request
# only the command and static library, then run real native tests separately.
make -C "$work/src" -j"${JOBS:-2}" CC="$work/target-cc" \
    AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" RANLIB=ranlib \
    CFLAGS='-Wall -O2 -D_FILE_OFFSET_BITS=64 -ffunction-sections -fdata-sections' \
    LDFLAGS='-static -Wl,--gc-sections' libbz2.a bzip2
install -d "$DESTDIR/app" "$DESTDIR/system/lib" "$DESTDIR/system/include" "$DESTDIR/system/share/licenses/bzip2"
install -m 755 "$work/src/bzip2" "$DESTDIR/app/bzip2"
install -m 644 "$work/src/libbz2.a" "$DESTDIR/system/lib/libbz2.a"
install -m 644 "$work/src/bzlib.h" "$DESTDIR/system/include/bzlib.h"
install -m 644 "$work/src/LICENSE" "$DESTDIR/system/share/licenses/bzip2/LICENSE"
