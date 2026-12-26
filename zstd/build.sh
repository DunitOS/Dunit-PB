#!/bin/sh
# Build upstream C implementation and single-thread native CLI/static library.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT to the native Dunit musl SDK}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
: "${DESTDIR:?set DESTDIR to an isolated package staging root}"
recipe=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
version=1.6.0
sha=2ba599ae2a257976278e7e71e998433a387bfd18aa7b78678229fd5d84f5e9b8
url=https://github.com/meta/zstd/releases/download/v$version/zstd-$version.tar.gz
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
mkdir -p "$DESTDIR"; DESTDIR=$(CDPATH= cd -- "$DESTDIR" && pwd)
export DUNIT_SYSROOT DUNIT_NATIVE_CC
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_HOST_CC
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
archive=$work/zstd-$version.tar.gz
if [ -n "${ZSTD_SOURCE_ARCHIVE:-}" ]; then
    cp -- "$ZSTD_SOURCE_ARCHIVE" "$archive"
else
    curl --fail --location --proto '=https' --tlsv1.2 "$url" -o "$archive"
fi
printf '%s  %s\n' "$sha" "$archive" | sha256sum --check --strict
tar -xzf "$archive" -C "$work"
cat > "$work/target-cc" <<'WRAPPER'
#!/bin/sh
# Upstream feature checks use `-x c -`; reset the language before the
# SDK wrapper appends native crt/libc archives. They are not C input.
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@" -x none
WRAPPER
chmod 755 "$work/target-cc"
src=$work/zstd-$version
patch --batch --forward -p1 --directory "$src" < "$recipe/dunit-stdout-only.patch"
# Use upstream portable path (native Dunit does not implement full openat /
# O_PATH), ordinary byte writes rather than sparse allocation, and baseline C.
# Neither an optional operation nor unsupported target syscall is emulated.
export CFLAGS='-O2 -ffunction-sections -fdata-sections -DDYNAMIC_BMI2=0 -DZSTD_NO_INTRINSICS -DXXH_VECTOR=XXH_SCALAR -DUTIL_HAVE_OPENAT=0 -DZSTD_SPARSE_DEFAULT=0 -DDUNIT_STDOUT_ONLY=1'
export LDFLAGS='-static -Wl,--gc-sections'
make -C "$src/lib" -j"${JOBS:-2}" CC="$work/target-cc" AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" \
  RANLIB=ranlib ZSTD_NO_ASM=1 ZSTD_LEGACY_SUPPORT=0 libzstd.a
make -C "$src/programs" -j"${JOBS:-2}" CC="$work/target-cc" AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" \
  RANLIB=ranlib ZSTD_NO_ASM=1 ZSTD_LEGACY_SUPPORT=0 HAVE_PTHREAD=0 HAVE_THREAD=0 \
  HAVE_ZLIB=0 HAVE_LZMA=0 HAVE_LZ4=0 BACKTRACE=0 zstd-release
install -d "$DESTDIR/app" "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/include" "$DESTDIR/system/share/licenses/zstd"
for cmd in zstd unzstd zstdcat; do install -m 755 "$src/programs/zstd" "$DESTDIR/app/$cmd"; done
install -m 644 "$src/lib/libzstd.a" "$DESTDIR/system/lib/libzstd.a"
for header in zstd.h zstd_errors.h zdict.h; do install -m 644 "$src/lib/$header" "$DESTDIR/system/include/$header"; done
sed -e 's|@PREFIX@|/system|g' -e 's|@EXEC_PREFIX@|${prefix}|g' -e 's|@LIBDIR@|${prefix}/lib|g' -e 's|@INCLUDEDIR@|${prefix}/include|g' -e "s|@VERSION@|$version|g" -e 's|@LIBS_PRIVATE@||g' -e 's|@LIBS_MT@||g' "$src/lib/libzstd.pc.in" > "$DESTDIR/system/lib/pkgconfig/libzstd.pc"
install -m 644 "$src/LICENSE" "$DESTDIR/system/share/licenses/zstd/LICENSE"
