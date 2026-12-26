#!/bin/sh
# Build the original portable xxHash C code and read-only upstream xxhsum CLI.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT to the native Dunit musl SDK}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
: "${DESTDIR:?set DESTDIR to an isolated package staging root}"
version=0.8.4
commit=c87183a77d67f7d37e3d2d1b7eaac5e7c695e4f0
sha=ed9fa05b338a5b308eca0c25e93fe4ba8e3adfaa6f94bedf1f39b0a0d1010751
url=https://codeload.github.com/Cyan4973/xxHash/tar.gz/$commit
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
mkdir -p "$DESTDIR"; DESTDIR=$(CDPATH= cd -- "$DESTDIR" && pwd)
export DUNIT_SYSROOT DUNIT_NATIVE_CC
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_HOST_CC
cc=$DUNIT_SYSROOT/bin/dunit-cc
ar=$DUNIT_SYSROOT/bin/x86_64-dunit-ar
[ -x "$cc" ] && [ -x "$ar" ] && [ -x "$DUNIT_NATIVE_CC" ]
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
archive=$work/xxhash-$version.tar.gz
if [ -n "${XXHASH_SOURCE_ARCHIVE:-}" ]; then
    cp -- "$XXHASH_SOURCE_ARCHIVE" "$archive"
else
    curl --fail --location --proto '=https' --tlsv1.2 "$url" -o "$archive"
fi
printf '%s  %s\n' "$sha" "$archive" | sha256sum --check --strict
tar -xzf "$archive" -C "$work"
cd "$work/xxHash-$commit"
export CC="$DUNIT_NATIVE_CC"
# Compile the original single-file library, no vector dispatch or optional ISA.
"$cc" -O2 -ffunction-sections -fdata-sections -mno-sse2 -DXXH_VECTOR=XXH_SCALAR -c xxhash.c -o xxhash.o
"$ar" rcsD libxxhash.a xxhash.o
# Link the original CLI against the same static library, not a Linux binary.
"$cc" -O2 -ffunction-sections -fdata-sections -mno-sse2 -DXXH_VECTOR=XXH_SCALAR -static -Wl,--gc-sections cli/*.c libxxhash.a -o xxhsum
install -d "$DESTDIR/app" "$DESTDIR/system/include" "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/share/licenses/xxhash" "$DESTDIR/system/share/man/man1"
for cmd in xxhsum xxh32sum xxh64sum xxh128sum xxh3sum; do install -m 755 xxhsum "$DESTDIR/app/$cmd"; done
install -m 644 libxxhash.a "$DESTDIR/system/lib/libxxhash.a"
install -m 644 xxhash.h "$DESTDIR/system/include/xxhash.h"
sed -e 's|@PREFIX@|/system|g' -e 's|@EXECPREFIX@|${prefix}|g' -e 's|@LIBDIR@|${prefix}/lib|g' -e 's|@INCLUDEDIR@|${prefix}/include|g' -e "s|@VERSION@|$version|g" libxxhash.pc.in > "$DESTDIR/system/lib/pkgconfig/libxxhash.pc"
install -m 644 LICENSE "$DESTDIR/system/share/licenses/xxhash/LICENSE.BSD-2-Clause"
install -m 644 cli/COPYING "$DESTDIR/system/share/licenses/xxhash/COPYING.GPL-2.0"
install -m 644 cli/xxhsum.1 "$DESTDIR/system/share/man/man1/xxhsum.1"
