#!/bin/sh
# Private directly supervised Git HTTPS helper, never the default installed Git.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT to the exact Dunit static SDK}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to the Dunit compiler wrapper}"
: "${DUNIT_ZLIB_PREFIX:?set the pinned native zlib system prefix}"
: "${DUNIT_CURL_PREFIX:?set the pinned native curl system prefix}"
: "${DUNIT_TLS_PREFIX:?set the pinned native Mbed TLS system prefix}"
: "${DESTDIR:?set a new isolated build result directory}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
rev=dec13ab65fd1479d0d70a320aeac692fd289dcf2
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_ZLIB_PREFIX=$(CDPATH= cd -- "$DUNIT_ZLIB_PREFIX" && pwd)
DUNIT_CURL_PREFIX=$(CDPATH= cd -- "$DUNIT_CURL_PREFIX" && pwd)
DUNIT_TLS_PREFIX=$(CDPATH= cd -- "$DUNIT_TLS_PREFIX" && pwd)
DESTDIR=$(realpath -m "$DESTDIR")
[ ! -e "$DESTDIR" ]
export DUNIT_SYSROOT DUNIT_NATIVE_CC
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_HOST_CC
(cd "$DUNIT_SYSROOT"; sha256sum --strict -c "$here/sysroot-pins.sha256")
(cd "$DUNIT_ZLIB_PREFIX"; sha256sum --strict -c "$here/zlib-pins.sha256")
(cd "$DUNIT_CURL_PREFIX"; sha256sum --strict -c "$here/curl-pins.sha256")
(cd "$DUNIT_TLS_PREFIX"; sha256sum --strict -c "$here/tls-pins.sha256")
printf '%s  %s\n' "$(cat "$here/native-cc.sha256")" "$DUNIT_NATIVE_CC" | sha256sum --strict -c -
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src"
if [ -n "${GIT_SRC:-}" ]; then upstream=$GIT_SRC; else git clone --no-checkout https://github.com/git/git.git "$work/upstream"; upstream=$work/upstream; fi
[ "$(git -C "$upstream" rev-parse --verify "$rev^{commit}")" = "$rev" ]
git -C "$upstream" archive "$rev" | tar -xf - -C "$work/src"
# Existing local-only Git read-open patch is shared; no permission checks are waived.
for patch in "$here/../patches/0001-native-read-open-config.patch" "$here/0001-direct-helper-grant.patch" "$here/0002-verified-https-only.patch"; do
    git -C "$work/src" apply --check "$patch"
    git -C "$work/src" apply "$patch"
done
# The already reviewed curl bootstrap is shared, unchanged.
cp "$here/../../curl/dunit_net_bootstrap.h" "$work/src/"
cat > "$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
cat > "$work/target-curl-config" <<'CONFIG'
#!/bin/sh
set -eu
case "${1:-}" in
 --vernum) printf '%s\n' 081800 ;;
 --version) printf '%s\n' 'libcurl 8.24.0' ;;
 *) echo 'Unqualified curl-config query' >&2; exit 2;;
esac
CONFIG
chmod 755 "$work/target-cc" "$work/target-curl-config"
(
 cd "$work/src"
 make -j"${JOBS:-2}" git git-remote-https \
   CC="$work/target-cc" AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" \
   uname_S=DunitOS uname_O=DunitOS uname_M=x86_64 \
   CFLAGS='-O2 -ffunction-sections -fdata-sections -DDUNIT_NATIVE_PORT -DDUNIT_NATIVE_HTTPS_HELPER' LDFLAGS='-static -Wl,--gc-sections' \
   prefix=/system bindir=/app gitexecdir=/system/libexec/git-core \
   GIT_VERSION=2.98.0 GIT_BUILT_FROM_COMMIT="$rev" \
   ZLIB_PATH="$DUNIT_ZLIB_PREFIX" \
   NO_RUST=YesPlease NO_REGEX=NeedsStartEnd NO_OPENSSL=YesPlease NO_EXPAT=YesPlease NO_GETTEXT=YesPlease NO_ICONV=YesPlease \
   NO_PTHREADS=YesPlease NO_UNIX_SOCKETS=YesPlease NO_PERL=YesPlease NO_PYTHON=YesPlease NO_TCLTK=YesPlease \
   HAVE_ALLOCA_H=YesPlease HAVE_PATHS_H=YesPlease HAVE_CLOCK_GETTIME=YesPlease HAVE_CLOCK_MONOTONIC=YesPlease \
   CSPRNG_METHOD=getrandom CURL_CONFIG="$work/target-curl-config" CURL_CFLAGS="-I$DUNIT_CURL_PREFIX/include" \
   CURL_LDFLAGS="$DUNIT_CURL_PREFIX/lib/libcurl.a $DUNIT_TLS_PREFIX/lib/libmbedtls.a $DUNIT_TLS_PREFIX/lib/libmbedx509.a $DUNIT_TLS_PREFIX/lib/libmbedcrypto.a -ldunit_posix_sockets"
)
# Do not install into /app or ordinary exec catalog: direct trusted fixture only.
mkdir "$DESTDIR"
install -m755 "$work/src/git" "$work/src/git-remote-https" "$DESTDIR/"
(cd "$DESTDIR"; sha256sum --strict -c "$here/proofs/artifact-pins.sha256")
