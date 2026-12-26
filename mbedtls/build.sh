#!/bin/sh
# Build the pinned upstream official release, including TF-PSA-Crypto, against
# the prepared native Dunit musl SDK. No host headers, libraries or target runs.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT to the native Dunit musl SDK}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
: "${DESTDIR:?set DESTDIR to an isolated package staging root}"
: "${MBEDTLS_SRC_ARCHIVE:?set MBEDTLS_SRC_ARCHIVE to the pinned release archive}"
: "${CMAKE:=cmake}"
expected=392215e5e4846df04e2f4c4516079303bd73edde837d8f3e68fb4d4d7ddf0126
printf '%s  %s\n' "$expected" "$MBEDTLS_SRC_ARCHIVE" | sha256sum -c -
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
tar -xjf "$MBEDTLS_SRC_ARCHIVE" --strip-components=1 -C "$work/src"
cat > "$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
chmod 755 "$work/target-cc"
# CMake is told this is a cross build. Dunit's musl SDK exports Linux-compatible
# headers, not a Linux host runtime. Keep search roots restricted to that SDK.
# Normalize debug source paths embedded in upstream logs for stable archives.
"$CMAKE" -S "$work/src" -B "$work/build" -G 'Unix Makefiles' \
    -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=x86_64 \
    -DCMAKE_C_COMPILER="$work/target-cc" \
    -DCMAKE_AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" \
    -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
    -DCMAKE_FIND_ROOT_PATH="$DUNIT_SYSROOT" \
    -DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER \
    -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY \
    -DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY \
    -DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY \
    "-DCMAKE_C_FLAGS=-ffunction-sections -fdata-sections -ffile-prefix-map=$work/src=/usr/src/mbedtls-4.1.2 -ffile-prefix-map=$work/build=/usr/src/mbedtls-4.1.2/build" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/system -DCMAKE_INSTALL_LIBDIR=lib \
    -DCMAKE_INSTALL_INCLUDEDIR=include \
    -DENABLE_PROGRAMS=OFF -DENABLE_TESTING=OFF -DGEN_FILES=OFF \
    -DUSE_STATIC_MBEDTLS_LIBRARY=ON -DUSE_SHARED_MBEDTLS_LIBRARY=OFF \
    -DUSE_STATIC_TF_PSA_CRYPTO_LIBRARY=ON -DUSE_SHARED_TF_PSA_CRYPTO_LIBRARY=OFF
"$CMAKE" --build "$work/build" --parallel "${JOBS:-2}"
DESTDIR="$DESTDIR" "$CMAKE" --install "$work/build"
licenses="$DESTDIR/system/share/licenses/mbedtls"
install -d "$licenses"
install -m 644 "$work/src/LICENSE" "$licenses/LICENSE"
install -m 644 "$work/src/tf-psa-crypto/LICENSE" "$licenses/TF-PSA-Crypto-LICENSE"
install -m 644 "$work/src/framework/LICENSE" "$licenses/framework-LICENSE"
install -m 644 "$work/src/tf-psa-crypto/framework/LICENSE" "$licenses/TF-PSA-Crypto-framework-LICENSE"
install -m 644 "$work/src/tf-psa-crypto/drivers/everest/README.md" "$licenses/Project-Everest-README.md"
install -m 644 "$work/src/tf-psa-crypto/drivers/p256-m/README.md" "$licenses/p256-m-README.md"
