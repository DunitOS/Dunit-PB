#!/bin/sh
# Build official Opus release as portable baseline x86_64 musl-static library.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT to the native Dunit musl SDK}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
: "${DESTDIR:?set DESTDIR to an isolated package stage}"
: "${OPUS_SRC:?set OPUS_SRC to the pinned official opus-1.6.1.tar.gz}"
: "${CMAKE:=cmake}"
sha=6ffcb593207be92584df15b32466ed64bbec99109f007c82205f0194572411a1
[ "$(sha256sum "$OPUS_SRC" | cut -d ' ' -f1)" = "$sha" ]
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
[ -x "$DUNIT_SYSROOT/bin/x86_64-dunit-ar" ]
mkdir -p "$DESTDIR"
DESTDIR=$(CDPATH= cd -- "$DESTDIR" && pwd)
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_HOST_CC
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src"
tar -xzf "$OPUS_SRC" --strip-components=1 -C "$work/src"
[ -f "$work/src/COPYING" ]
cat > "$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
chmod 755 "$work/target-cc"
# Retain floating API and upstream hardening. No optional CPU extensions, DRED,
# OSCE, custom modes, host programs, test corpora, fuzzing, or fast math.
# The pinned SDK intentionally excludes GCC intrinsic headers. Upstream
# celt/float_cast.h checks __SSE__ independently of OPUS_DISABLE_INTRINSICS;
# hide only that macro to select its existing C99 lrintf/lrint implementation.
# This does not change the compiler x86-64 ABI or target ISA. The real CMake
# target link checks must find C99 rounding; no host headers are added.
"$CMAKE" -S "$work/src" -B "$work/build" -G 'Unix Makefiles' \
    -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=x86_64 \
    -DCMAKE_C_COMPILER="$work/target-cc" -DCMAKE_AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" \
    -DCMAKE_FIND_ROOT_PATH="$DUNIT_SYSROOT" \
    -DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER \
    -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY \
    -DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY \
    -DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY \
    "-DCMAKE_C_FLAGS=-U__SSE__ -ffunction-sections -fdata-sections -ffile-prefix-map=$work/src=/usr/src/opus-1.6.1 -ffile-prefix-map=$work/build=/usr/src/opus-1.6.1/build" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/system \
    -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include \
    -DBUILD_SHARED_LIBS=OFF -DOPUS_BUILD_SHARED_LIBRARY=OFF \
    -DOPUS_BUILD_TESTING=OFF -DOPUS_BUILD_PROGRAMS=OFF \
    -DOPUS_FIXED_POINT=OFF -DOPUS_ENABLE_FLOAT_API=ON \
    -DOPUS_HARDENING=ON -DOPUS_DISABLE_INTRINSICS=ON \
    -DOPUS_CUSTOM_MODES=OFF -DOPUS_DRED=OFF -DOPUS_OSCE=OFF \
    -DOPUS_FUZZING=OFF -DOPUS_FAST_MATH=OFF \
    -DOPUS_INSTALL_PKG_CONFIG_MODULE=ON -DOPUS_INSTALL_CMAKE_CONFIG_MODULE=ON
grep -Eq '^HAVE_LRINTF:INTERNAL=1$' "$work/build/CMakeCache.txt"
"$CMAKE" --build "$work/build" --parallel "${JOBS:-2}"
DESTDIR="$DESTDIR" "$CMAKE" --install "$work/build"
install -d "$DESTDIR/system/share/licenses/opus"
install -m 644 "$work/src/COPYING" "$DESTDIR/system/share/licenses/opus/COPYING"
