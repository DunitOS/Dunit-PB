#!/bin/bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${DUNIT_QT_CANDIDATE:?relocated combined-desktop prefix}" "${DUNIT_WORK_ROOT:?isolated workspace}" "${DUNIT_CXX_SDK:?}" "${DUNIT_SYSROOT:?}" "${DUNIT_LLVM_BIN:?}" "${CMAKE_ABI_MODULES:?}" "${CMAKE:?}" "${NOTEPAD_SRC:?pinned official archive}"
[ "$#" -eq 1 ] || { echo 'usage: build-combined.sh <new build root>' >&2; exit 2; }
b=$(realpath "$DUNIT_QT_CANDIDATE"); out=$(realpath -m "$1"); root=$(realpath "$DUNIT_WORK_ROOT"); src=$(realpath "$NOTEPAD_SRC"); sdk=$(realpath "$here/../../../qt-sdk")
case "$out/" in "$root/"*) ;; *) exit 2;; esac
[ "$out" != "$root" ] && [ ! -e "$out" ]
printf '%s  %s\n' 80ed1ebbc71cbbc8ecd142cba58a8ce4585acd7375c0e83a02295102e06e9493 "$src" | sha256sum -c -
(cd "$b"; for pins in combined-artifact-pins.sha256 combined-quick-artifact-pins.sha256 extra-artifact-pins.sha256 uitools-artifact-pins.sha256; do sha256sum -c "$sdk/$pins"; done)
mkdir -p "$out/src" "$out/pinned"
tar xf "$src" --strip-components=1 -C "$out/src"
(cd "$out/src"; patch -p1 < "$here/0001-dunit-native-cmake.patch")
cp "$here/dunit-entry.cpp" "$out/src/"
python3 - "$src" "$out/src" <<'PY'
import sys,tarfile,hashlib,pathlib
root=pathlib.Path(sys.argv[2]); total=0
with tarfile.open(sys.argv[1]) as t:
    for member in t.getmembers():
        if not member.isfile():continue
        rel=pathlib.PurePosixPath(member.name).relative_to(pathlib.PurePosixPath(member.name).parts[0]); total+=1
        if str(rel)=='CMakeLists.txt':continue
        p=root/rel; assert p.is_file() and not p.is_symlink() and p.read_bytes()==t.extractfile(member).read(),rel
assert total==42,total
print('Original 42 upstream files preserved except scoped CMake adaptation; separate entry adapter')
PY
cp "$sdk/"{toolchain.cmake,DunitQtPlatform.cmake} "$out/"
cp "$sdk/import.cpp" "$out/pinned/"; cp "$b/platform/"*.a "$out/pinned/"
python3 "$DUNIT_CXX_SDK/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$DUNIT_SYSROOT" --source-root "$b" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$b/runtime-packages/libcxx" --libcxxabi-package "$b/runtime-packages/libcxxabi" --libunwind-package "$b/runtime-packages/libunwind" --builtins-package "$b/runtime-packages/builtins" --output "$out/profile"
python3 - "$sdk/runtime-inputs.json" "$out/profile/runtime.json" <<'PY'
import json,sys
expected,actual=(json.load(open(p)) for p in sys.argv[1:])
for key,value in expected.items():assert actual.get(key)==value,key
PY
export SOURCE_DATE_EPOCH=1783249821 LD_LIBRARY_PATH="$b/host/lib"
"$CMAKE" -S "$out/src" -B "$out" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$out/toolchain.cmake" -DDUNIT_QT_CANDIDATE="$b" -DCMAKE_BUILD_TYPE=Release
"$CMAKE" --build "$out" -j2 -v

mkdir -p "$out/overlay/assets/icons" "$out/overlay/system/share/licenses/notepad"
cp "$out/src/src/images/app_icon.png" "$out/overlay/assets/icons/notepad.png"
cp "$out/src/LICENSE" "$out/overlay/system/share/licenses/notepad/"
