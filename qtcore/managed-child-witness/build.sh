#!/bin/bash
set -euo pipefail
: "${CANDIDATE_DIR:?qualified QtWidgets build tree}" "${DUNIT_CXX_SDK:?}" "${DUNIT_SYSROOT:?}" "${DUNIT_CXX_RUNTIME_ROOT:?}" "${DUNIT_LLVM_BIN:?}" "${CMAKE_ABI_MODULES:?}" "${READBACK_PLUGIN:?}" "${CLIPBOARD_BRIDGE:?}" "${DUNIT_OS_ROOT:?}"
[ "$#" -eq 1 ]
here=$(cd "$(dirname "$0")" && pwd);work=$(realpath "$CANDIDATE_DIR");build=$(realpath -m "$1");[ ! -e "$build" ];mkdir "$build";cp "$here/"{parent.cpp,child.cpp} "$build/"
python3 "$DUNIT_CXX_SDK/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$DUNIT_SYSROOT" --source-root "$work" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$DUNIT_CXX_RUNTIME_ROOT/libcxx" --libcxxabi-package "$DUNIT_CXX_RUNTIME_ROOT/libcxxabi" --libunwind-package "$DUNIT_CXX_RUNTIME_ROOT/libunwind" --builtins-package "$DUNIT_CXX_RUNTIME_ROOT/builtins" --output "$build/profile"
python3 - "$here/runtime-inputs.json" "$build/profile/runtime.json" <<'PY_VERIFY'
import json,sys
from pathlib import Path
expected,actual=(json.loads(Path(arg).read_text()) for arg in sys.argv[1:])
for key,value in expected.items():
    if actual.get(key)!=value:raise SystemExit("Generated native runtime fingerprint mismatch: "+key)
PY_VERIFY
mapfile -t resource_rel < <(awk '{print $2}' "$here/resources.sha256")
(cd "$work/build";sha256sum --quiet -c "$here/resources.sha256")
resources=();for rel in "${resource_rel[@]}";do resources+=("$work/build/$rel");done
(cd "$work/build";sha256sum --quiet -c "$here/archives.sha256")
cp "$READBACK_PLUGIN" "$build/libqdunit_readback.a";cp "$CLIPBOARD_BRIDGE" "$build/libdunit_qpa_private.a"
cd "$build"
sha256sum --quiet -c <<'HASH'
72440cc9b7e23e23ac7d6e5d51ea56482b4f70d639ddf6cb1c00076b585b946a  libdunit_qpa_private.a
c296b898122c4931fcf1beba97b1e13d441892650fc6474780a74e4b4024bfad  libqdunit_readback.a
HASH
"$build/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit -D__dunit__=1 -D_GNU_SOURCE=1 -std=c++20 -O2 -Wall -Wextra -Werror -c child.cpp -o child.o
"$build/profile/dunit-runtime-cxx" child.o -Wl,--no-undefined -o qprocess_child
"$build/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit -D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_GUI_LIB -DQT_WIDGETS_LIB -DQT_NO_DEBUG -I"$work/build/include" -I"$work/build/include/QtGui" -I"$work/build/include/QtCore" -I"$work/build/include/QtWidgets" -I"$work/source/mkspecs/dunit-clang" -std=c++20 -O2 -Wall -Wextra -Werror -c parent.cpp -o parent.o
"$build/profile/dunit-runtime-cxx" parent.o "${resources[@]}" -Wl,--start-group libqdunit_readback.a libdunit_qpa_private.a "$work/build/lib/libQt6Widgets.a" "$work/build/lib/libQt6Gui.a" "$work/build/lib/libQt6Core.a" "$work/build/lib/libQt6BundledFreetype.a" "$work/build/lib/libQt6BundledHarfbuzz.a" "$work/build/lib/libQt6BundledLibpng.a" "$work/build/lib/libQt6BundledPcre2.a" "$work/build/lib/libQt6BundledZLIB.a" -Wl,--end-group -Wl,--no-undefined -o qprocess_parent
python3 "$DUNIT_OS_ROOT/tools/check_userspace_elf.py" qprocess_parent qprocess_child
sha256sum qprocess_parent qprocess_child
