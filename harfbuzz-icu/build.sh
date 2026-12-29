#!/bin/bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}" "${DUNIT_LLVM_BIN:?set DUNIT_LLVM_BIN}" "${DUNIT_CXX_PREFIX:?set DUNIT_CXX_PREFIX}" "${DUNIT_HARFBUZZ_PREFIX:?set DUNIT_HARFBUZZ_PREFIX}" "${DUNIT_FREETYPE_PREFIX:?set DUNIT_FREETYPE_PREFIX}" "${DUNIT_ICU_PREFIX:?set DUNIT_ICU_PREFIX}" "${DESTDIR:?set DESTDIR}"
for v in DUNIT_SYSROOT DUNIT_LLVM_BIN DUNIT_CXX_PREFIX DUNIT_HARFBUZZ_PREFIX DUNIT_FREETYPE_PREFIX DUNIT_ICU_PREFIX; do printf -v "$v" '%s' "$(realpath "${!v}")"; done
DESTDIR=$(realpath -m "$DESTDIR")
unset CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
printf '%s  %s\n' 46620cda5a60ec3b3a33d9616d7c37478e366ba9fa30b816694d4417f5cd161d "$DUNIT_HARFBUZZ_PREFIX/lib/libharfbuzz.a" ebe6be23af75fe84df2cb0a3a49eceb4a099990790abadc8ee0f75c42178deb6 "$DUNIT_HARFBUZZ_PREFIX/include/harfbuzz/hb-features.h" e9fd25d386bf5929e41076b7e785b2c53000846483c141fc69eec1dd7364f435 "$DUNIT_ICU_PREFIX/lib/libicuuc.a" | sha256sum -c -
"$DUNIT_LLVM_BIN/clang++" --version | grep -q '23.1.5'
work=$(mktemp -d); trap 'rm -rf -- "$work"' EXIT HUP INT TERM; cd "$work"
if [[ -n ${HARFBUZZ_SRC:-} ]]; then cp "$HARFBUZZ_SRC" source.tar.xz; else curl --proto '=https' -fL 'https://github.com/harfbuzz/harfbuzz/releases/download/15.2.0/harfbuzz-15.2.0.tar.xz' -o source.tar.xz; fi
printf '%s\n' 'e2ec49090744383cdbe7df808c1cedaafba06a97be8dc4211fe546ba585f12cb  source.tar.xz' | sha256sum -c -
tar xf source.tar.xz
resource=$("$DUNIT_LLVM_BIN/clang" -print-resource-dir)
"$DUNIT_LLVM_BIN/clang++" --target=x86_64-unknown-dunit --no-default-config --sysroot="$DUNIT_SYSROOT" -nostdinc -D__DUNIT__=1 -D_GNU_SOURCE -fno-stack-protector -fno-pic -nostdinc++ -isystem "$DUNIT_CXX_PREFIX/include/c++/v1" -isystem "$DUNIT_SYSROOT/include" -isystem "$resource/include" \
 -O2 -DHAVE_PTHREAD=1 -DHAVE_ATEXIT=1 -DHB_NO_MMAP=1 -DNDEBUG -DHAVE_FREETYPE=1 -DHAVE_FT_GET_TRANSFORM=1 -DHAVE_FT_GET_VAR_BLEND_COORDINATES=1 -DHAVE_FT_SET_VAR_BLEND_COORDINATES=1 -DHAVE_FT_DONE_MM_VAR=1 -DHAVE_ICU=1 \
 -I"$DUNIT_FREETYPE_PREFIX/include/freetype2" -I"$DUNIT_HARFBUZZ_PREFIX/include/harfbuzz" -I"$DUNIT_ICU_PREFIX/include" -c harfbuzz-15.2.0/src/hb-icu.cc -o hb-icu.o
"$DUNIT_LLVM_BIN/llvm-ar" csrD libharfbuzz-icu.a hb-icu.o
install -d "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/include/harfbuzz" "$DESTDIR/system/share/licenses/harfbuzz-icu"
install -m 644 libharfbuzz-icu.a "$DESTDIR/system/lib/"
install -m 644 harfbuzz-15.2.0/src/hb-icu.h "$DESTDIR/system/include/harfbuzz/"
install -m 644 "$here/source/harfbuzz-icu.pc" "$DESTDIR/system/lib/pkgconfig/"
install -m 644 harfbuzz-15.2.0/COPYING "$DESTDIR/system/share/licenses/harfbuzz-icu/"
