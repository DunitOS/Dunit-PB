#!/bin/bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${DUNIT_QT_CANDIDATE:?qualified installed desktop SDK}" "${DUNIT_WORK_ROOT:?isolated workspace}" "${ZINT_SRC:?pinned upstream archive}" "${DUNIT_CXX_SDK:?}" "${DUNIT_SYSROOT:?}" "${DUNIT_LLVM_BIN:?}" "${CMAKE_ABI_MODULES:?}" "${CMAKE:?}"
[ "$#" -eq 1 ]; out=$(realpath -m "$1"); b=$(realpath "$DUNIT_QT_CANDIDATE"); root=$(realpath "$DUNIT_WORK_ROOT")
case "$out/" in "$root/"*) ;; *) exit 2;; esac
[ "$out" != "$root" ] && [ ! -e "$out" ]
printf '%s  %s\n' 9f09d2ba0838291188fb9fdea36a864b5e1fdd9c1ff9eb1ac673fa38dbfe69cc "$ZINT_SRC" | sha256sum -c -
(cd "$b"; sha256sum -c "$here/../qt-sdk/artifact-pins.sha256"; sha256sum -c "$here/../qt-sdk/extra-artifact-pins.sha256"; sha256sum -c "$here/../qt-sdk/uitools-artifact-pins.sha256")
mkdir -p "$out"/{src,pinned,assets}
tar xf "$ZINT_SRC" --strip-components=1 -C "$out/src"
(cd "$out/src"; patch -p1 < "$here/patches/0001-dunit-native-qt-sdk.patch")
cp "$here/dunit-entry.cpp" "$out/src/frontend_qt/"
cp "$here/../qt-sdk/"{toolchain.cmake,DunitQtPlatform.cmake} "$out/"
cp "$here/../qt-sdk/import.cpp" "$out/pinned/"
cp "$b/platform/"*.a "$out/pinned/"
python3 "$DUNIT_CXX_SDK/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$DUNIT_SYSROOT" --source-root "$b" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$b/runtime-packages/libcxx" --libcxxabi-package "$b/runtime-packages/libcxxabi" --libunwind-package "$b/runtime-packages/libunwind" --builtins-package "$b/runtime-packages/builtins" --output "$out/profile"
export LD_LIBRARY_PATH="$b/host/lib"
"$CMAKE" -S "$out/src" -B "$out" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$out/toolchain.cmake" -DDUNIT_QT_CANDIDATE="$b" -DCMAKE_BUILD_TYPE=Release -DZINT_SHARED=OFF -DZINT_STATIC=ON -DZINT_USE_GS1SE=OFF -DZINT_USE_PNG=OFF -DZINT_USE_QT=ON -DZINT_QT6=ON -DZINT_TEST=OFF -DZINT_UNINSTALL=OFF
"$CMAKE" --build "$out" --target zint-qt -j2 -v
printf '%s  %s\n' 92e95316adeb70cec4a0722368f705ef92210bed2a4eab4153071e1cdf6c4c38 "$out/frontend_qt/zint-qt" | sha256sum -c -
python3 - "$out/src/frontend_qt/res/zint-qt.ico" "$out/assets/zint-qt.png" <<'PY'
from PIL import Image
import sys
im=Image.open(sys.argv[1]).convert("RGBA");im.thumbnail((64,64));im.save(sys.argv[2])
PY
cp "$out/src/frontend_qt/COPYING" "$out/assets/"
