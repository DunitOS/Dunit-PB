#!/bin/sh
# Build the official utf8proc release with its shipped generated Unicode data.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT to the native Dunit musl SDK}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
: "${DESTDIR:?set DESTDIR to an isolated package stage}"
: "${UTF8PROC_SRC:?set UTF8PROC_SRC to a prepared pinned upstream Git checkout}"
: "${CMAKE:=cmake}"
rev=79cdd5ab40c79afa559f689ffc13b76812dee1ac
[ "$(git -C "$UTF8PROC_SRC" rev-parse --verify "$rev^{commit}")" = "$rev" ]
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
git -C "$UTF8PROC_SRC" archive "$rev" | tar -xf - -C "$work/src"
[ -f "$work/src/utf8proc_data.c" ] && [ -f "$work/src/LICENSE.md" ]
cat > "$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
chmod 755 "$work/target-cc"
# Cross-build only the upstream library and shipped Unicode data. The optional
# upstream full test suite downloads external data and includes fuzzing; it is
# not needed for this bounded native positive qualification.
"$CMAKE" -S "$work/src" -B "$work/build" -G 'Unix Makefiles' \
    -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=x86_64 \
    -DCMAKE_C_COMPILER="$work/target-cc" -DCMAKE_AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" \
    -DCMAKE_FIND_ROOT_PATH="$DUNIT_SYSROOT" \
    -DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER \
    -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY \
    -DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY \
    -DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY \
    "-DCMAKE_C_FLAGS=-ffunction-sections -fdata-sections -ffile-prefix-map=$work/src=/usr/src/utf8proc-2.12.0 -ffile-prefix-map=$work/build=/usr/src/utf8proc-2.12.0/build" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/system \
    -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include \
    -DBUILD_SHARED_LIBS=OFF -DUTF8PROC_INSTALL=ON -DUTF8PROC_ENABLE_TESTING=OFF
"$CMAKE" --build "$work/build" --parallel "${JOBS:-2}"
DESTDIR="$DESTDIR" "$CMAKE" --install "$work/build"
install -d "$DESTDIR/system/share/licenses/utf8proc"
install -m 644 "$work/src/LICENSE.md" "$DESTDIR/system/share/licenses/utf8proc/LICENSE.md"
