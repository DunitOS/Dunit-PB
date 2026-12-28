#!/bin/bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${DUNIT_QT_CANDIDATE:?relocated installed Qt prefix root}" "${DUNIT_WORK_ROOT:?isolated workspace}" "${DUNIT_CXX_SDK:?exact native SDK tools}" "${DUNIT_SYSROOT:?exact strict native sysroot}" "${DUNIT_LLVM_BIN:?exact qualified LLVM}" "${CMAKE_ABI_MODULES:?pinned host ABI sources}" "${CMAKE:?exact CMake}"
[ "$#" -eq 2 ] || { echo "usage: prepare-consumer.sh widgets|quick|contact|combined|combined-desktop|combined-data <new consumer build>" >&2; exit 2; }
mode=$1; b=$(realpath "$DUNIT_QT_CANDIDATE"); out=$(realpath -m "$2"); root=$(realpath "$DUNIT_WORK_ROOT")
[[ "$mode" == widgets || "$mode" == quick || "$mode" == contact || "$mode" == combined || "$mode" == combined-desktop || "$mode" == combined-data ]]
case "$out/" in "$root/"*) ;; *) exit 2;; esac
[ "$out" != "$root" ] && [ ! -e "$out" ]
if [[ "$mode" == combined || "$mode" == combined-desktop || "$mode" == combined-data ]]; then
  (cd "$b"; sha256sum -c "$here/combined-artifact-pins.sha256"; sha256sum -c "$here/combined-quick-artifact-pins.sha256")
else
  (cd "$b"; sha256sum -c "$here/artifact-pins.sha256")
  if [ "$mode" != widgets ]; then (cd "$b"; sha256sum -c "$here/quick-artifact-pins.sha256"); fi
fi
if [[ "$mode" == combined-desktop || "$mode" == combined-data ]]; then
  (cd "$b"; sha256sum -c "$here/extra-artifact-pins.sha256"; sha256sum -c "$here/uitools-artifact-pins.sha256")
fi
if [ "$mode" = combined-data ]; then (cd "$b"; sha256sum -c "$here/data-artifact-pins.sha256"); fi
mkdir -p "$out/pinned"
cp -a "$here/$mode" "$out/src"
cp "$here/"{toolchain.cmake,DunitQtPlatform.cmake} "$out/"
cp "$here/import.cpp" "$out/pinned/"
cp "$b/platform/"*.a "$out/pinned/"
if [ "$mode" = combined ]; then
  # The upstream generated QML plugin init objects and Dunit Platform supply imports.
  sed '/^Q_IMPORT_PLUGIN(/d' "$here/../qtquick/combined/tests/qt_controls_fixture.cpp" > "$out/src/qt_controls_fixture.cpp"
fi
if [ "$mode" = contact ]; then
  : "${QT_DECLARATIVE_SRC:?official original QtDeclarative archive}"
  printf '%s  %s\n' 91853e52d7ba958bfd85ea46b5efcf4a3b28b02e7bcd0e7c97a7b797ed6d1ecc "$QT_DECLARATIVE_SRC" | sha256sum -c -
  tar xf "$QT_DECLARATIVE_SRC" --strip-components=4 -C "$out/src" qtdeclarative-everywhere-src-6.12.1/examples/quickcontrols/contactlist
  # Restore the Dunit CMake launcher project; upstream source and resources are unchanged.
  cp "$here/contact/CMakeLists.txt" "$out/src/"
  (cd "$out/src"; sha256sum -c "$here/contact/upstream.sha256")
fi
python3 "$DUNIT_CXX_SDK/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$DUNIT_SYSROOT" --source-root "$b" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$b/runtime-packages/libcxx" --libcxxabi-package "$b/runtime-packages/libcxxabi" --libunwind-package "$b/runtime-packages/libunwind" --builtins-package "$b/runtime-packages/builtins" --output "$out/profile"
python3 - "$here/runtime-inputs.json" "$out/profile/runtime.json" <<'PY'
import json,sys
expected,actual=(json.load(open(p)) for p in sys.argv[1:])
for key,value in expected.items():assert actual.get(key)==value,key
PY
if [ "$mode" != widgets ]; then export LD_LIBRARY_PATH="$b/host/lib"; fi
"$CMAKE" -S "$out/src" -B "$out" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$out/toolchain.cmake" -DDUNIT_QT_CANDIDATE="$b" -DCMAKE_BUILD_TYPE=Release
"$CMAKE" --build "$out" -j2 -v
