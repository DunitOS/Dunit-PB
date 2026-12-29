#!/bin/sh
# Build the real upstream subset-only source units alongside qualified core.
set -eu
: "${DUNIT_CXX_SDK:?verified Dunit tools/sdk}"
: "${DUNIT_LLVM_BIN:?LLVM 23.1.5 bin}"
: "${DUNIT_SUBSET_BUILD_SYSROOT:?historical f183 verified compile sysroot}"
: "${DUNIT_SUBSET_BUILD_RUNTIME:?matched f183 runtime packages}"
: "${DUNIT_SUBSET_LINK_SYSROOT:?strict current 4c verified link sysroot}"
: "${DUNIT_SUBSET_LINK_RUNTIME:?matched 4c runtime packages}"
: "${DUNIT_SUBSET_BUILTINS:?builtins package directory}"
: "${DUNIT_HARFBUZZ_CORE:?verified core DESTDIR}"
: "${DUNIT_HARFBUZZ_FREETYPE:?verified freetype DESTDIR}"
: "${DUNIT_HARFBUZZ_ZLIB:?verified zlib DESTDIR}"
: "${DESTDIR:?destination}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
DESTDIR=$(realpath -m "$DESTDIR")
export DUNIT_LLVM_BIN
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/source" "$work/build"
if [ -n "${HARFBUZZ_SRC:-}" ]; then cp "$HARFBUZZ_SRC" "$work/source.tar.xz"; else
 curl --proto '=https' -fL 'https://github.com/harfbuzz/harfbuzz/releases/download/15.2.0/harfbuzz-15.2.0.tar.xz' -o "$work/source.tar.xz"
fi
printf 'e2ec49090744383cdbe7df808c1cedaafba06a97be8dc4211fe546ba585f12cb  %s\n' "$work/source.tar.xz" | sha256sum -c -
tar xf "$work/source.tar.xz" --strip-components=1 -C "$work/source"
for lane in build link; do
 if [ "$lane" = build ]; then sysroot="$DUNIT_SUBSET_BUILD_SYSROOT"; runtime="$DUNIT_SUBSET_BUILD_RUNTIME"; else sysroot="$DUNIT_SUBSET_LINK_SYSROOT"; runtime="$DUNIT_SUBSET_LINK_RUNTIME"; fi
 python3 "$DUNIT_CXX_SDK/dunit_cxx_runtime_project.py" --mode static \
  --sysroot "$sysroot" --source-root "$work/source" --llvm-bin "$DUNIT_LLVM_BIN" \
  --libcxx-package "$runtime/libcxx" --libcxxabi-package "$runtime/libcxxabi" --libunwind-package "$runtime/libunwind" \
  --builtins-package "$DUNIT_SUBSET_BUILTINS" --output "$work/profile-$lane"
 python3 - "$here/$lane-runtime-inputs.json" "$work/profile-$lane/runtime.json" <<'PY'
import json,sys
e=json.load(open(sys.argv[1]));p=json.load(open(sys.argv[2]))
if {k:p.get(k) for k in e}!=e:raise SystemExit("unqualified subset runtime profile")
PY
done
python3 - "$work/source/src" <<'PY'
import re,sys,pathlib
p=pathlib.Path(sys.argv[1]);pat=r'^\s*#include\s+"([^"]+\.cc)"\s*$'
core=set(re.findall(pat,(p/'harfbuzz.cc').read_text(),re.M));subset=re.findall(pat,(p/'harfbuzz-subset.cc').read_text(),re.M)
only=[name for name in subset if name not in core]
assert len(only)==18 and len(set(only))==18 and "hb-subset.cc" in only and "graph/gsubgpos-context.cc" in only
assert all((p/x).is_file() for x in only)
(p/'dunit-subset.cc').write_text(''.join(f'#include "{x}"\n' for x in only))
PY
cd "$work/build"; mkdir deps
cp -a "$DUNIT_HARFBUZZ_FREETYPE/system/include/freetype2" deps/
cp "$DUNIT_HARFBUZZ_FREETYPE/system/lib/libfreetype.a" "$DUNIT_HARFBUZZ_FREETYPE/system/lib/pkgconfig/freetype2.pc" "$DUNIT_HARFBUZZ_ZLIB/system/lib/libz.a" "$DUNIT_HARFBUZZ_ZLIB/system/lib/pkgconfig/zlib.pc" deps/
(cd deps; sha256sum -c "$here/ft-deps.sha256")
cp "$DUNIT_HARFBUZZ_CORE/system/lib/libharfbuzz.a" deps/
printf '46620cda5a60ec3b3a33d9616d7c37478e366ba9fa30b816694d4417f5cd161d  deps/libharfbuzz.a\n' | sha256sum -c -
"$work/profile-build/dunit-runtime-cxx" -O2 -DHAVE_PTHREAD=1 -DHAVE_ATEXIT=1 -DHB_NO_MMAP=1 -DNDEBUG -DHAVE_FREETYPE=1 -DHAVE_FT_GET_TRANSFORM=1 -DHAVE_FT_SET_VAR_BLEND_COORDINATES=1 -DHAVE_FT_GET_VAR_BLEND_COORDINATES=1 -DHAVE_FT_DONE_MM_VAR=1 -Ideps/freetype2 -c ../source/src/dunit-subset.cc -o hb-subset.o
"$work/profile-build/dunit-runtime-ar" csrD libharfbuzz-subset.a hb-subset.o
cp -a "$DUNIT_HARFBUZZ_CORE/system/include/harfbuzz" deps/
for h in hb-subset.h hb-subset-serialize.h hb-subset-depend.h; do cp "../source/src/$h" deps/harfbuzz/; done
cp "$here/tests/witness.c" "$here/tests/font_data.h" .
"$work/profile-link/dunit-runtime-cc" -O2 -Werror -Ideps/harfbuzz -c witness.c -o witness.o
"$work/profile-link/dunit-runtime-cxx" witness.o libharfbuzz-subset.a deps/libharfbuzz.a deps/libfreetype.a deps/libz.a -o hb_subset_witness
install -d "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/include/harfbuzz" "$DESTDIR/system/share/licenses/harfbuzz-subset"
install -m 644 libharfbuzz-subset.a "$DESTDIR/system/lib/"
for h in hb-subset.h hb-subset-serialize.h hb-subset-depend.h; do install -m 644 "../source/src/$h" "$DESTDIR/system/include/harfbuzz/"; done
install -m 644 ../source/COPYING "$DESTDIR/system/share/licenses/harfbuzz-subset/COPYING"
cat > "$DESTDIR/system/lib/pkgconfig/harfbuzz-subset.pc" <<'PC'
prefix=/system
libdir=${prefix}/lib
includedir=${prefix}/include/harfbuzz
Name: harfbuzz-subset
Description: HarfBuzz OpenType subset companion, static Dunit SDK
Version: 15.2.0
Requires: harfbuzz = 15.2.0
Libs: -L${libdir} -lharfbuzz-subset
Cflags: -I${includedir}
PC
if [ -n "${DUNIT_SUBSET_WITNESS:-}" ]; then install -m 755 hb_subset_witness "$DUNIT_SUBSET_WITNESS"; fi
