#!/bin/sh
# Build the pinned libvpx software decoders with the native Dunit musl SDK.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT to the native Dunit musl SDK}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
: "${DESTDIR:?set DESTDIR to an isolated package stage}"
: "${LIBVPX_SRC:?set LIBVPX_SRC to the pinned libvpx-1.17.0 archive}"
sha=1020f184046187baa2985dbde38e0691f49c44088bca7a1842b0236c6081dc0a
[ "$(sha256sum "$LIBVPX_SRC" | cut -d ' ' -f1)" = "$sha" ]
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
[ -x "$DUNIT_SYSROOT/bin/x86_64-dunit-ar" ] && [ -x "$DUNIT_SYSROOT/bin/x86_64-dunit-strip" ]
mkdir -p "$DESTDIR"
DESTDIR=$(CDPATH= cd -- "$DESTDIR" && pwd)
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_HOST_CC
export LC_ALL=C
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src" "$work/build"
tar -xzf "$LIBVPX_SRC" --strip-components=1 -C "$work/src"
[ -f "$work/src/LICENSE" ] && [ -f "$work/src/PATENTS" ]
cat > "$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
chmod 755 "$work/target-cc"
# Upstream generic C target: real pthread link check, no optional CPU dispatch
# or assembly/intrinsic headers. The compiler's baseline x86_64 ISA remains.
# Retain PIC for downstream native static aggregates and omit the encoders,
# high bitdepth, WebM I/O, examples and test executables. Demuxing is separate.
cd "$work/build"
CC="$work/target-cc" CXX="$work/target-cc" LD="$work/target-cc" \
AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" STRIP="$DUNIT_SYSROOT/bin/x86_64-dunit-strip" \
../src/configure --target=generic-gnu --prefix=/system --libdir=/system/lib \
    --enable-static --disable-shared --enable-pic \
    --enable-vp8 --enable-vp9 --disable-vp8-encoder --disable-vp9-encoder \
    --enable-vp8-decoder --enable-vp9-decoder --disable-vp9-highbitdepth \
    --disable-runtime-cpu-detect --disable-x86-asm --enable-multithread \
    --disable-examples --disable-tools --disable-docs --disable-unit-tests \
    --disable-webm-io --disable-libyuv --disable-install-bins --disable-install-srcs \
    --disable-postproc --disable-vp9-postproc \
    '--extra-cflags=-ffunction-sections -fdata-sections -ffile-prefix-map=../src=/usr/src/libvpx-1.17.0 -ffile-prefix-map=./=/usr/src/libvpx-1.17.0/build/'
# Require the actual generated state; do not make a silently downgraded build.
for feature in CONFIG_VP8_DECODER CONFIG_VP9_DECODER CONFIG_MULTITHREAD HAVE_PTHREAD_H CONFIG_PIC CONFIG_STATIC; do
    grep -qx "#define $feature 1" vpx_config.h
done
for feature in CONFIG_VP8_ENCODER CONFIG_VP9_ENCODER CONFIG_RUNTIME_CPU_DETECT HAVE_X86_ASM CONFIG_VP9_HIGHBITDEPTH CONFIG_SHARED; do
    grep -qx "#define $feature 0" vpx_config.h
done
make -j"${JOBS:-2}"
make DESTDIR="$DESTDIR" install
install -d "$DESTDIR/system/share/licenses/libvpx"
install -m 644 "$work/src/LICENSE" "$work/src/PATENTS" "$DESTDIR/system/share/licenses/libvpx/"
