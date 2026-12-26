#!/bin/sh
# Native libarchive release, only the previously qualified target zlib.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC}"
: "${ZLIB_ROOT:?set ZLIB_ROOT to the independently qualified zlib package root}"
: "${DESTDIR:?set DESTDIR}"
sha=eee4c0cd98fd69ca77fa1d8aaca8fc5ecbb93551f3f577ab4fa81cee86faa950
url=https://github.com/libarchive/libarchive/releases/download/v3.8.12/libarchive-3.8.12.tar.xz
recipe=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
ZLIB_ROOT=$(CDPATH= cd -- "$ZLIB_ROOT" && pwd)
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_HOST_CC
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
# Native qualification receipt from the pinned zlib1.4 source tree.
(cd "$ZLIB_ROOT"; sha256sum -c <<'CHECKSUM'
16eb40b0363fbf80da187a3a8b937e664e88a0ec345ec73c38612c8689828209  system/lib/libz.a
2c404dcaa08709c2a129aea18f3dad4fb5acc5cb52ef12b6223bf8e78c195801  system/include/zlib.h
7e5944546a1bdd0b1a447e7fea51c9b808b6db8de9aaa22787de8c09f40e8f2d  system/include/zconf.h
CHECKSUM
)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src"
if [ -n "${LIBARCHIVE_SRC:-}" ]; then
    cp -- "$LIBARCHIVE_SRC" "$work/upstream.tar.xz"
else
    curl --proto '=https' -fL "$url" -o "$work/upstream.tar.xz"
fi
printf '%s  %s\n' "$sha" "$work/upstream.tar.xz" | sha256sum -c -
python3 - "$work/upstream.tar.xz" "$work/src" <<'PY'
import sys,tarfile
root="libarchive-3.8.12"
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
chmod 755 "$work/target-cc"
cd "$work/src/libarchive-3.8.12"
patch -p1 < "$recipe/patches/0001-config-sub-dunit.patch"
[ "$(build/autoconf/config.sub x86_64-unknown-dunit)" = x86_64-unknown-dunit ]
# Native Dunit is not Linux; the target compiler is a host GCC wrapper, so
# suppress its Linux OS predefines. Probe target musl headers/functions
# using the real target wrapper, not cached host capabilities.
# Explicitly disable unqualified optional external libraries and metadata
# features; no extraction or permission-setting behavior is qualified.
PKG_CONFIG=false CC="$work/target-cc" AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" RANLIB=ranlib \
CFLAGS='-O2 -ffunction-sections -fdata-sections -U__linux__ -U__linux -Ulinux' \
CPPFLAGS="-I$ZLIB_ROOT/system/include" LDFLAGS="-L$ZLIB_ROOT/system/lib" \
./configure --build="$(build/autoconf/config.guess)" --host=x86_64-unknown-dunit --prefix=/system \
    --enable-option-checking=fatal --disable-shared --enable-static --disable-rpath \
    --disable-bsdtar --disable-bsdcat --disable-bsdcpio --disable-bsdunzip \
    --enable-posix-regex-lib=libc --disable-xattr --disable-acl \
    --with-zlib --without-bz2lib --without-libb2 --without-iconv \
    --without-lz4 --without-zstd --without-lzma --without-lzo2 \
    --without-cng --without-mbedtls --without-nettle --without-openssl --without-md \
    --without-xml2 --without-xmllite --without-bsdxml --without-expat
# Assert that the target-probed qualified backend was actually selected and
# no disabled external backend slipped in.
grep -q '^#define HAVE_LIBZ 1$' config.h
grep -q '^#define HAVE_ZLIB_H 1$' config.h
if grep -E '^#define HAVE_LIB(BZ2|B2|LZ4|ZSTD|LZMA|LZO2|CRYPTO|XML2|EXPAT|BSDXML|XMLLITE|MD|NETTLE|MBEDCRYPTO) 1$' config.h; then
    echo "unexpected optional external library selected" >&2; exit 1
fi
make -j"${JOBS:-2}" libarchive.la
install -d "$DESTDIR/system/lib" "$DESTDIR/system/include" "$DESTDIR/system/share/licenses/libarchive"
install -m 644 .libs/libarchive.a "$DESTDIR/system/lib/libarchive.a"
install -m 644 libarchive/archive.h libarchive/archive_entry.h "$DESTDIR/system/include/"
install -m 644 COPYING "$DESTDIR/system/share/licenses/libarchive/COPYING"
python3 "$recipe/collect-notices.py" libarchive "$work/NOTICES.txt"
install -m 644 "$work/NOTICES.txt" "$DESTDIR/system/share/licenses/libarchive/NOTICES.txt"
if [ -n "${LIBARCHIVE_CONFIG_PROOF:-}" ]; then
    install -d "$LIBARCHIVE_CONFIG_PROOF"
    install -m 644 config.h config.log "$LIBARCHIVE_CONFIG_PROOF/"
fi
