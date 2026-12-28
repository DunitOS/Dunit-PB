#!/usr/bin/env bash
set -euo pipefail
: "${CANDIDATE_DIR:?qualified QtWidgets candidate}" "${DUNIT_CXX_SDK:?qualified existing Dunit SDK tools}" "${DUNIT_SYSROOT:?qualified SDK sysroot}" "${DUNIT_CXX_RUNTIME_ROOT:?qualified static C++ runtime packages}" "${DUNIT_LLVM_BIN:?qualified LLVM tools}" "${CMAKE_ABI_MODULES:?pinned CMake ABI input directory}" "${READBACK_PLUGIN:?qualified native QPA archive}" "${CLIPBOARD_BRIDGE:?qualified native QPA sealed bridge}" "${DUNIT_OS_ROOT:?DunitOS ELF verifier source}" "${KEYBOARD_WITNESS_WORK:?new build directory}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
work=$(realpath "$CANDIDATE_DIR"); build=$(realpath -m "$KEYBOARD_WITNESS_WORK")
[ ! -e "$build" ]
case "$build/" in "$work/"*) echo 'output must remain outside completed Qt candidate' >&2; exit 2;; esac
[ "$(sha256sum "$READBACK_PLUGIN" |cut -d' ' -f1)" = c296b898122c4931fcf1beba97b1e13d441892650fc6474780a74e4b4024bfad ]
[ "$(sha256sum "$CLIPBOARD_BRIDGE" |cut -d' ' -f1)" = 72440cc9b7e23e23ac7d6e5d51ea56482b4f70d639ddf6cb1c00076b585b946a ]
(cd "$work/build"; sha256sum -c "$work/artifacts.sha256"; sha256sum -c "$here/../../clipboard/resources.sha256")
mkdir -p "$build"
cp "$here/keyboard_fixture.cpp" "$build/"
cp "$READBACK_PLUGIN" "$build/libqdunit_readback.a"
cp "$CLIPBOARD_BRIDGE" "$build/libdunit_qpa_private.a"
python3 "$DUNIT_CXX_SDK/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$DUNIT_SYSROOT" --source-root "$work" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$DUNIT_CXX_RUNTIME_ROOT/libcxx" --libcxxabi-package "$DUNIT_CXX_RUNTIME_ROOT/libcxxabi" --libunwind-package "$DUNIT_CXX_RUNTIME_ROOT/libunwind" --builtins-package "$DUNIT_CXX_RUNTIME_ROOT/builtins" --output "$build/profile"
python3 - "$here/../../../../qtwidgets/cmake-consumer/runtime-inputs.json" "$build/profile/runtime.json" <<'PY_VERIFY'
import json,sys
from pathlib import Path
expected,actual=(json.loads(Path(arg).read_text()) for arg in sys.argv[1:])
for key,value in expected.items():
    if actual.get(key)!=value:raise SystemExit("Generated native runtime fingerprint mismatch: "+key)
PY_VERIFY
mapfile -t resource_rel < <(awk '{print $2}' "$here/../../clipboard/resources.sha256")
resources=();for rel in "${resource_rel[@]}";do resources+=("$work/build/$rel");done
cd "$build"
"$build/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit -D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_GUI_LIB -DQT_WIDGETS_LIB -DQT_NO_DEBUG -I"$work/build/include" -I"$work/build/include/QtGui" -I"$work/build/include/QtCore" -I"$work/build/include/QtWidgets" -I"$work/source/mkspecs/dunit-clang" -std=c++20 -O2 -Wall -Wextra -Werror -c keyboard_fixture.cpp -o keyboard_fixture-final.o
"$build/profile/dunit-runtime-cxx" keyboard_fixture-final.o "${resources[@]}" -Wl,--start-group libqdunit_readback.a libdunit_qpa_private.a "$work/build/lib/libQt6Widgets.a" "$work/build/lib/libQt6Gui.a" "$work/build/lib/libQt6Core.a" "$work/build/lib/libQt6BundledFreetype.a" "$work/build/lib/libQt6BundledHarfbuzz.a" "$work/build/lib/libQt6BundledLibpng.a" "$work/build/lib/libQt6BundledPcre2.a" "$work/build/lib/libQt6BundledZLIB.a" -Wl,--end-group -Wl,--no-undefined -o keyboard_fixture-final
python3 "$DUNIT_OS_ROOT/tools/check_userspace_elf.py" keyboard_fixture-final
sha256sum -c <<'PIN'
9dd5a7d7346a0bd8bf792c8e569340df916fdcd84b8020ad3dc869f78bdc4673  keyboard_fixture-final
PIN
