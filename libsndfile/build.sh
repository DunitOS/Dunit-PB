#!/bin/sh
# Build official libsndfile source for the default static built-in-codec profile.
# Only trusted, generated PCM WAV is qualified; see README before use.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT to the native Dunit musl SDK}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
: "${DESTDIR:?set DESTDIR to an isolated package stage}"
: "${SNDFILE_SRC:?set SNDFILE_SRC to the pinned official libsndfile-1.2.2.tar.xz}"
: "${CMAKE:=cmake}"
sha=3799ca9924d3125038880367bf1468e53a1b7e3686a934f098b7e1d286cdb80e
[ "$(sha256sum "$SNDFILE_SRC" | cut -d ' ' -f1)" = "$sha" ]
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
DUNIT_HOST_CXX=${DUNIT_HOST_CXX:-c++}
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
[ -x "$DUNIT_SYSROOT/bin/x86_64-dunit-ar" ]
mkdir -p "$DESTDIR"
DESTDIR=$(CDPATH= cd -- "$DESTDIR" && pwd)
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_HOST_CC DUNIT_HOST_CXX
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src"
tar -xJf "$SNDFILE_SRC" --strip-components=1 -C "$work/src"
[ -f "$work/src/COPYING" ] && [ -f "$work/src/AUTHORS" ]
cat > "$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
# Upstream CMake project enables CXX language detection even with no C++
# targets; use a native sysroot wrapper for that trivial probe too.
cat > "$work/target-cxx" <<'WRAPPER'
#!/bin/sh
exec env DUNIT_HOST_CC="$DUNIT_HOST_CXX" CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
chmod 755 "$work/target-cc" "$work/target-cxx"
# Disable optional external formats/ALSA/programs/tests; built-in codecs remain
# upstream, not qualified by the narrow WAV witness. No pretend host probes.
# The SDK has no compiler intrinsic headers. Upstream sfconfig.h tests the
# compiler __SSE2__ macro even when its immintrin.h probe is negative. Hide
# that macro only, selecting the existing generic C path without changing
# the compiler baseline ISA or ABI or adding host include directories.
"$CMAKE" -S "$work/src" -B "$work/build" -G 'Unix Makefiles' \
    -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=x86_64 \
    -DCMAKE_C_COMPILER="$work/target-cc" -DCMAKE_CXX_COMPILER="$work/target-cxx" \
    -DCMAKE_AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" \
    -DCMAKE_FIND_ROOT_PATH="$DUNIT_SYSROOT" \
    -DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER \
    -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY \
    -DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY \
    -DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY \
    -DCMAKE_DISABLE_FIND_PACKAGE_ALSA=TRUE -DCMAKE_DISABLE_FIND_PACKAGE_Sndio=TRUE \
    -DCMAKE_DISABLE_FIND_PACKAGE_Ogg=TRUE -DCMAKE_DISABLE_FIND_PACKAGE_Vorbis=TRUE \
    -DCMAKE_DISABLE_FIND_PACKAGE_FLAC=TRUE -DCMAKE_DISABLE_FIND_PACKAGE_Opus=TRUE \
    -DCMAKE_DISABLE_FIND_PACKAGE_mp3lame=TRUE -DCMAKE_DISABLE_FIND_PACKAGE_mpg123=TRUE \
    -DCMAKE_DISABLE_FIND_PACKAGE_Speex=TRUE -DCMAKE_DISABLE_FIND_PACKAGE_SQLite3=TRUE \
    "-DCMAKE_C_FLAGS=-U__SSE2__ -ffunction-sections -fdata-sections -fstack-protector-strong -ffile-prefix-map=$work/src=/usr/src/libsndfile-1.2.2 -ffile-prefix-map=$work/build=/usr/src/libsndfile-1.2.2/build" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/system \
    -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include \
    -DCMAKE_INSTALL_DOCDIR=share/doc/libsndfile \
    -DBUILD_SHARED_LIBS=OFF -DENABLE_EXTERNAL_LIBS=OFF -DENABLE_MPEG=OFF \
    -DENABLE_EXPERIMENTAL=OFF -DBUILD_TESTING=OFF -DBUILD_REGTEST=OFF \
    -DBUILD_PROGRAMS=OFF -DBUILD_EXAMPLES=OFF -DENABLE_CPACK=OFF \
    -DENABLE_CPU_CLIP=OFF -DENABLE_PACKAGE_CONFIG=ON -DINSTALL_PKGCONFIG_MODULE=ON
"$CMAKE" --build "$work/build" --parallel "${JOBS:-2}"
DESTDIR="$DESTDIR" "$CMAKE" --install "$work/build"
install -d "$DESTDIR/system/share/licenses/libsndfile"
install -m 644 "$work/src/COPYING" "$work/src/AUTHORS" "$DESTDIR/system/share/licenses/libsndfile/"
