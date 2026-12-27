#!/bin/sh
# Build documented official core amalgamation + real hb-ft via exact SDK.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT to verified static runtime sysroot}"
: "${DUNIT_CXX_SDK:?set DUNIT_CXX_SDK to verified Dunit tools/sdk}"
: "${DUNIT_CXX_RUNTIME_ROOT:?set DUNIT_CXX_RUNTIME_ROOT to verified runtime packages directory}"
: "${DUNIT_LLVM_BIN:?set DUNIT_LLVM_BIN to verified LLVM 23.1.5 bin directory}"
: "${DUNIT_HARFBUZZ_FREETYPE:?set DUNIT_HARFBUZZ_FREETYPE to qualified FreeType DESTDIR}"
: "${DUNIT_HARFBUZZ_ZLIB:?set DUNIT_HARFBUZZ_ZLIB to qualified zlib DESTDIR}"
: "${DESTDIR:?set DESTDIR}"
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_CXX_SDK=$(CDPATH= cd -- "$DUNIT_CXX_SDK" && pwd)
DUNIT_CXX_RUNTIME_ROOT=$(CDPATH= cd -- "$DUNIT_CXX_RUNTIME_ROOT" && pwd)
DUNIT_LLVM_BIN=$(CDPATH= cd -- "$DUNIT_LLVM_BIN" && pwd)
DUNIT_HARFBUZZ_FREETYPE=$(CDPATH= cd -- "$DUNIT_HARFBUZZ_FREETYPE" && pwd)
DUNIT_HARFBUZZ_ZLIB=$(CDPATH= cd -- "$DUNIT_HARFBUZZ_ZLIB" && pwd)
DESTDIR=$(realpath -m "$DESTDIR")
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
export DUNIT_LLVM_BIN
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/source" "$work/build"
sha=e2ec49090744383cdbe7df808c1cedaafba06a97be8dc4211fe546ba585f12cb
url=https://github.com/harfbuzz/harfbuzz/releases/download/15.2.0/harfbuzz-15.2.0.tar.xz
if [ -n "${HARFBUZZ_SRC:-}" ]; then
    cp -- "$HARFBUZZ_SRC" "$work/source.tar.xz"
else
    curl --proto '=https' -fL "$url" -o "$work/source.tar.xz"
fi
printf '%s  %s\n' "$sha" "$work/source.tar.xz" | sha256sum -c -
tar xf "$work/source.tar.xz" --strip-components=1 -C "$work/source"
python3 "$DUNIT_CXX_SDK/dunit_cxx_runtime_project.py" --mode static \
    --sysroot "$DUNIT_SYSROOT" --source-root "$work/source" --llvm-bin "$DUNIT_LLVM_BIN" \
    --libcxx-package "$DUNIT_CXX_RUNTIME_ROOT/libcxx" --libcxxabi-package "$DUNIT_CXX_RUNTIME_ROOT/libcxxabi" \
    --libunwind-package "$DUNIT_CXX_RUNTIME_ROOT/libunwind" --builtins-package "$DUNIT_CXX_RUNTIME_ROOT/builtins" \
    --output "$work/profile"
# The generated project profile checks all runtime receipts, archives, headers,
# compiler version, path boundaries and ELF types. Match the exact qualified
# runtime fingerprints, not an arbitrary Linux C++ or musl ABI.
python3 - "$here/runtime-inputs.json" "$work/profile/runtime.json" <<'PY'
import json,sys
from pathlib import Path
expected=json.loads(Path(sys.argv[1]).read_text())
profile=json.loads(Path(sys.argv[2]).read_text())
if {k:profile.get(k) for k in expected} != expected:
    raise SystemExit('unqualified HarfBuzz C++ runtime inputs')
PY
cd "$work/build"
# Stage only the exact separately qualified target inputs inside the build
# directory; this is ordinary project dependency staging, not expanding the
# SDK's source/include/link path policy. Verify all real headers and archives.
mkdir deps
cp -a "$DUNIT_HARFBUZZ_FREETYPE/system/include/freetype2" deps/
cp "$DUNIT_HARFBUZZ_FREETYPE/system/lib/libfreetype.a" \
    "$DUNIT_HARFBUZZ_FREETYPE/system/lib/pkgconfig/freetype2.pc" \
    "$DUNIT_HARFBUZZ_ZLIB/system/lib/libz.a" \
    "$DUNIT_HARFBUZZ_ZLIB/system/lib/pkgconfig/zlib.pc" deps/
(cd deps
 if find . ! -type f ! -type d | grep .; then exit 1; fi
 find . -type f -print0 | LC_ALL=C sort -z | xargs -0 sha256sum > "$work/actual-ft.sha256"
 cmp "$here/ft-deps.sha256" "$work/actual-ft.sha256"
 sha256sum -c "$here/ft-deps.sha256")
# Upstream Meson checks these four optional FreeType hooks. Compile and link
# real declarations against the exact target archives through the SDK; no
# host-based feature assumptions or stub success. No runtime variation claim.
cp "$here/tests/probe_ft.c" .
"$work/profile/dunit-runtime-cc" -O2 -Werror -Ideps/freetype2 -c probe_ft.c -o probe_ft.o
"$work/profile/dunit-runtime-cxx" probe_ft.o deps/libfreetype.a deps/libz.a -o probe_ft
nm -g --defined-only probe_ft > hooks.txt
for f in FT_Get_Transform FT_Get_Var_Blend_Coordinates FT_Set_Var_Blend_Coordinates FT_Done_MM_Var; do
    grep -Eq "[[:space:]]T $f$" hooks.txt
done
# All original core flags, actual supported FreeType feature declarations,
# and standard release mode; no HarfBuzz source modification.
"$work/profile/dunit-runtime-cxx" -O2 -DHAVE_PTHREAD=1 -DHAVE_ATEXIT=1 \
    -DHB_NO_MMAP=1 -DNDEBUG -DHAVE_FREETYPE=1 -DHAVE_FT_GET_TRANSFORM=1 \
    -DHAVE_FT_GET_VAR_BLEND_COORDINATES=1 -DHAVE_FT_SET_VAR_BLEND_COORDINATES=1 \
    -DHAVE_FT_DONE_MM_VAR=1 -Ideps/freetype2 -c ../source/src/harfbuzz.cc -o harfbuzz.o
"$work/profile/dunit-runtime-ar" csrD libharfbuzz.a harfbuzz.o
nm -u harfbuzz.o > external.txt
grep -Eq '[[:space:]]pthread_mutex_lock$' external.txt
grep -Eq '[[:space:]]pthread_mutex_unlock$' external.txt
for f in FT_New_Memory_Face FT_Reference_Face FT_Done_Face FT_Get_Advance FT_Load_Glyph; do
    grep -Eq "[[:space:]]U $f$" external.txt
done
if grep -Eq '[[:space:]](mmap|mprotect|dlopen)$' external.txt; then
    echo 'unexpected mmap/foreign loader dependency' >&2; exit 1
fi
install -d "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/include/harfbuzz" "$DESTDIR/system/share/licenses/harfbuzz"
install -m 644 libharfbuzz.a "$DESTDIR/system/lib/libharfbuzz.a"
# Exact upstream core and selected hb-ft public headers only.
python3 - "$work/source/src" "$DESTDIR/system/include/harfbuzz" <<'PY'
import re,sys,shutil
from pathlib import Path
src,out=map(Path,sys.argv[1:]);data=(src/'meson.build').read_text()
m=re.search(r'^hb_base_headers = files\(\n(.*?)\n\)',data,re.S|re.M)
if not m: raise SystemExit('upstream base-header inventory not found')
headers=re.findall(r"'([A-Za-z0-9._-]+)'",m.group(1))+['hb-version.h','hb-ft.h']
if len(headers)!=len(set(headers)) or not {'hb.h','hb-ot.h','hb-version.h'} <= set(headers):
    raise SystemExit('invalid core header inventory')
for h in headers: shutil.copyfile(src/h,out/h)
s=(src/'hb-features.h.in').read_text();s=s.replace('#mesondefine HB_HAS_FREETYPE','#define HB_HAS_FREETYPE 1');s=re.sub(r'^#mesondefine (HB_HAS_[A-Z0-9_]+)$',r'/* #undef \1 */',s,flags=re.M)
if '#mesondefine ' in s: raise SystemExit('unknown optional feature template')
(out/'hb-features.h').write_text(s)
PY
install -m 644 ../source/COPYING "$DESTDIR/system/share/licenses/harfbuzz/COPYING"
install -m 644 ../source/src/ms-use/COPYING "$DESTDIR/system/share/licenses/harfbuzz/COPYING-ms-use"
cat > "$DESTDIR/system/lib/pkgconfig/harfbuzz.pc" <<'PC'
prefix=/system
libdir=${prefix}/lib
includedir=${prefix}/include/harfbuzz
Name: harfbuzz
Description: HarfBuzz OpenType shaping with FreeType (Dunit static C++ SDK runtime)
Version: 15.2.0
Requires.private: freetype2 zlib
Libs: -L${libdir} -lharfbuzz
Libs.private: -lc++ -lc++abi -lunwind
Cflags: -I${includedir}
PC
