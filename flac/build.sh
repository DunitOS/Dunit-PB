#!/bin/sh
# Native upstream scalar, single-threaded libFLAC only (no Ogg or CLI).
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC}"
: "${DESTDIR:?set DESTDIR}"
sha=f2c1c76592a82ffff8413ba3c4a1299b6c7ab06c734dee03fd88630485c2b920
url=https://downloads.xiph.org/releases/flac/flac-1.5.0.tar.xz
recipe=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
DUNIT_HOST_CXX=${DUNIT_HOST_CXX:-c++}
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_HOST_CC DUNIT_HOST_CXX
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src"
if [ -n "${FLAC_SRC:-}" ]; then
    cp -- "$FLAC_SRC" "$work/upstream.tar.xz"
else
    curl --proto '=https' -fL "$url" -o "$work/upstream.tar.xz"
fi
printf '%s  %s\n' "$sha" "$work/upstream.tar.xz" | sha256sum -c -
python3 - "$work/upstream.tar.xz" "$work/src" <<'PY'
import sys,tarfile
root="flac-1.5.0"
with tarfile.open(sys.argv[1]) as archive:
    for m in archive.getmembers():
        if not (m.name==root or m.name.startswith(root+"/")) or not(m.isdir() or m.isfile()):
            raise ValueError(f"unexpected release member {m.name}")
    archive.extractall(sys.argv[2],filter="data")
PY
cat > "$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
cat > "$work/target-cxx" <<'WRAPPER'
#!/bin/sh
exec env DUNIT_HOST_CC="$DUNIT_HOST_CXX" CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
chmod 755 "$work/target-cc" "$work/target-cxx"
cd "$work/src/flac-1.5.0"
patch -p1 < "$recipe/patches/0001-config-sub-dunit.patch"
[ "$(./config.sub x86_64-unknown-dunit)" = x86_64-unknown-dunit ]
# Native compiler wrapper, no host Linux predefines, scalar codec for the
# baseline ISA. Build no optional command-line, C++ or Ogg dependencies.
PKG_CONFIG=false CC="$work/target-cc" CXX="$work/target-cxx" \
AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" RANLIB=ranlib \
CFLAGS='-O2 -ffunction-sections -fdata-sections -U__linux__ -U__linux -Ulinux' \
./configure --build="$(./config.guess)" --host=x86_64-unknown-dunit --prefix=/system \
  --enable-option-checking=fatal --enable-static --disable-shared --disable-rpath \
  --disable-asm-optimizations --disable-avx --disable-multithreading \
  --disable-ogg --disable-oggtest --disable-cpplibs --disable-programs \
  --disable-examples --disable-doxygen-docs --disable-version-from-git \
  --without-libiconv-prefix
grep -q '^#define FLAC__NO_ASM' config.h
grep -q '^#define FLAC__HAS_X86INTRIN 0$' config.h
grep -q '^#define FLAC__HAS_NEONINTRIN 0$' config.h
grep -q '^#define FLAC__HAS_OGG 0$' config.h
if grep -q '^#define HAVE_PTHREAD ' config.h; then
    echo "unexpected multithreading selected" >&2; exit 1
fi
make -C src/libFLAC -j"${JOBS:-2}" libFLAC.la
install -d "$DESTDIR/system/lib" "$DESTDIR/system/include/FLAC" "$DESTDIR/system/share/licenses/flac"
install -m 644 src/libFLAC/.libs/libFLAC.a "$DESTDIR/system/lib/libFLAC.a"
install -m 644 include/FLAC/*.h "$DESTDIR/system/include/FLAC/"
install -m 644 COPYING.Xiph "$DESTDIR/system/share/licenses/flac/COPYING.Xiph"
if [ -n "${FLAC_CONFIG_PROOF:-}" ]; then
    install -d "$FLAC_CONFIG_PROOF"
    install -m 644 config.h config.log "$FLAC_CONFIG_PROOF/"
fi
