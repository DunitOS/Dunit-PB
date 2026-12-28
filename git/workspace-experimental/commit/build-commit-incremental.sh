#!/bin/bash
set -eu
# Run with the pinned host tools and managed HTTPS build already available.
: "${GIT_MANAGED_BUILD_ROOT:?previous native HTTPS dependencies}" "${GIT_NATIVE_SOURCE:?prepared pinned Git source tree}" "${DUNIT_NATIVE_CC:?native compiler wrapper}" "${DUNIT_SYSROOT:?exact native static sysroot}"
ROOT=$(realpath "$GIT_MANAGED_BUILD_ROOT")
P=$(realpath "$GIT_NATIVE_SOURCE")
export DUNIT_NATIVE_CC DUNIT_SYSROOT
make -C "$P" -j4 git CC="$ROOT/target-cc" AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" uname_S=DunitOS uname_O=DunitOS uname_M=x86_64 CFLAGS='-O2 -ffunction-sections -fdata-sections -DDUNIT_NATIVE_PORT -DDUNIT_NATIVE_HTTPS_HELPER' LDFLAGS='-static -Wl,--gc-sections' prefix=/system bindir=/app gitexecdir=/system/libexec/git-core GIT_VERSION=2.98.0 GIT_BUILT_FROM_COMMIT=dec13ab65fd1479d0d70a320aeac692fd289dcf2 ZLIB_PATH="$ROOT/zlib/system" NO_RUST=YesPlease NO_REGEX=NeedsStartEnd NO_OPENSSL=YesPlease NO_EXPAT=YesPlease NO_GETTEXT=YesPlease NO_ICONV=YesPlease NO_PTHREADS=YesPlease NO_UNIX_SOCKETS=YesPlease NO_PERL=YesPlease NO_PYTHON=YesPlease NO_TCLTK=YesPlease HAVE_ALLOCA_H=YesPlease HAVE_PATHS_H=YesPlease HAVE_CLOCK_GETTIME=YesPlease HAVE_CLOCK_MONOTONIC=YesPlease CSPRNG_METHOD=getrandom CURL_CONFIG="$ROOT/target-curl-config" CURL_CFLAGS="-I$ROOT/curl/system/include" CURL_LDFLAGS="$ROOT/curl/system/lib/libcurl.a $ROOT/mbedtls/system/lib/libmbedtls.a $ROOT/mbedtls/system/lib/libmbedx509.a $ROOT/mbedtls/system/lib/libmbedcrypto.a -ldunit_posix_sockets"
