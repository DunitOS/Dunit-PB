#!/bin/bash
# Fresh interpreter-only QtQml on the separately qualified strict native Core.
set -euo pipefail
: "${CANDIDATE_DIR:?qualified fresh strict QtCore candidate root}" "${QML_WORK:?fresh direct child of candidate build}" "${QT_DECLARATIVE_SRC:?official pinned source archive}" "${QT_BASE_HOST:?official matching host package}" "${QT_DECLARATIVE_HOST:?official matching host package}" "${QT_HOST_ICU:?official host ICU package}" "${DUNIT_STRICT_OS_ROOT:?strict Dunit SDK checkout}" "${DUNIT_SYSROOT:?fresh strict static sysroot}" "${DUNIT_LLVM_BIN:?LLVM23.1.5}" "${CMAKE_ABI_MODULES:?exact 3.31.6 Modules}" "${CMAKE:?exact CMake3.31.6}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd); c=$(realpath "$CANDIDATE_DIR"); w=$(realpath -m "$QML_WORK"); os=$(realpath "$DUNIT_STRICT_OS_ROOT"); sysroot=$(realpath "$DUNIT_SYSROOT"); export DUNIT_LLVM_BIN DUNIT_STRICT_OS_ROOT="$os"
[ "$(dirname "$w")" = "$c/build" ]; [ ! -e "$w" ]; [ -d "$c/source" ]; runtime="$c/runtime-packages"
(cd "$c/build"; sha256sum -c "$here/proofs/core-artifacts.sha256")
(cd "$here/.."; sha256sum --quiet -c "$here/proofs/base-recipe.sha256")
(cd "$here/../../qtcore/strict/provenance"; sha256sum --quiet -c "$here/proofs/strict-prerequisite-source.sha256")
for n in libcxx libcxxabi libunwind builtins; do cmp "$runtime/$n/build.json" "$here/../../qtcore/strict/proofs/runtime-proof/$n.json"; done
printf '%s  %s\n' 91853e52d7ba958bfd85ea46b5efcf4a3b28b02e7bcd0e7c97a7b797ed6d1ecc "$QT_DECLARATIVE_SRC" 4d788ab11c38af56f0d6fead23cf6e133e5fb9c8c31ffe41bfc1df2a21c1dc39 "$QT_BASE_HOST" f1099a9debf5c610ea4d59504dda85b62536febc62e68f47e47cb65c870f08d5 "$QT_DECLARATIVE_HOST" 5e2f2e0016e4c3264a2eb38073e65f4a39b7aea8d48424e205551b3ac44c5937 "$QT_HOST_ICU" 4c018503f82c25b84898206260c2347ff4b5e54f61a284d550953e2e30b3a138 "$sysroot/lib/libc.a" | sha256sum -c -
mkdir -p "$w/source" "$w/host-ext" "$w/native-fixture"
tar xf "$QT_DECLARATIVE_SRC" --strip-components=1 -C "$w/source" --exclude='*/tests' --exclude='*/examples' --exclude='*/doc' --exclude='*/.git'
tar xf "$QT_DECLARATIVE_SRC" --strip-components=1 -C "$w/source" qtdeclarative-everywhere-src-6.12.1/src/qml/doc
(cd "$w/source"; patch -p1 < "$here/../patches/0001-dunit-interpreter-only.patch")
python3 "$here/../extract-host.py" "$QT_BASE_HOST" "$w/host-ext" qtbase
python3 "$here/../extract-host.py" "$QT_DECLARATIVE_HOST" "$w/host-ext" qtdeclarative
python3 "$here/../extract-host.py" "$QT_HOST_ICU" "$w/host-ext/lib" icu
cp -an "$c/host/host-prefix/." "$w/host-ext/"
for x in Qt6CoreTools Qt6GuiTools Qt6WidgetsTools Qt6HostInfo Qt6; do
 if [ -d "$c/host/host-prefix/lib/cmake/$x" ]; then
   rm -rf "$w/host-ext/lib/cmake/$x"; cp -a "$c/host/host-prefix/lib/cmake/$x" "$w/host-ext/lib/cmake/"
 fi
done
python3 "$os/tools/sdk/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$sysroot" --source-root "$c" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$runtime/libcxx" --libcxxabi-package "$runtime/libcxxabi" --libunwind-package "$runtime/libunwind" --builtins-package "$runtime/builtins" --output "$w/profile"
python3 - "$here/proofs/runtime-inputs.json" "$w/profile/runtime.json" "$c/profile/runtime.json" <<'PY'
import json,sys
from pathlib import Path
expected,actual,core=(json.loads(Path(x).read_text()) for x in sys.argv[1:]); paths={'sysroot','project_source','packages','cmake_abi_modules'}
normalize=lambda v:{k:x for k,x in v.items() if k not in paths}
assert normalize(expected)==normalize(actual)==normalize(core),'unqualified strict runtime profile or Core mismatch'
PY
export LD_LIBRARY_PATH="$w/host-ext/lib"
echo "cf73a4d7e1a8e3db13a221fbff841d70b87946b6e4020f28a42e7885dec85a74  $w/host-ext/libexec/qmltyperegistrar" | sha256sum -c -
"$w/host-ext/libexec/qmltyperegistrar" --version
args=(); for d in "$c"/build/lib/cmake/Qt6*; do [ ! -f "$d/$(basename "$d")Config.cmake" ] || args+=("-D$(basename "$d")_DIR=$d"); done
"$CMAKE" -S "$w/source" -B "$w/build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$w/profile/toolchain-runtime.cmake" "${args[@]}" -DCMAKE_PREFIX_PATH="$c/build" -DQT_HOST_PATH="$w/host-ext" -DQT_HOST_PATH_CMAKE_DIR="$w/host-ext/lib/cmake" -DQt6QmlTools_DIR="$w/host-ext/lib/cmake/Qt6QmlTools" -DQT_BUILD_TESTS=OFF -DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_TOOLS_BY_DEFAULT=OFF -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DCMAKE_NO_SYSTEM_FROM_IMPORTED=TRUE -DBUILD_WITH_PCH=OFF -DQT_GENERATE_SBOM=OFF -DFEATURE_qml_jit=OFF -DFEATURE_qml_network=OFF -DFEATURE_qml_debug=OFF -DFEATURE_qml_labs=OFF -DFEATURE_qml_worker_script=OFF -DFEATURE_qml_type_loader_thread=OFF -DFEATURE_qml_designsupport=OFF > "$w/configure.log" 2>&1
for n in jit network debug worker_script type_loader_thread; do grep -Fxq "QT_FEATURE_qml_${n}:INTERNAL=OFF" "$w/build/CMakeCache.txt"; done
grep -Fxq 'Qt6Gui_DIR:PATH=Qt6Gui_DIR-NOTFOUND' "$w/build/CMakeCache.txt"; grep -Fxq 'Qt6Widgets_DIR:PATH=Qt6Widgets_DIR-NOTFOUND' "$w/build/CMakeCache.txt"
# Empty expected generator output dirs only, not replacement generated files.
mkdir -p "$w/build/src/qml/"{compiler,jsruntime,memory,qml,qmldirparser,Qml_autogen/include,.generated/release}
"$CMAKE" --build "$w/build" --target Qml Qml_resources_1 -j "${JOBS:-3}" > "$w/build.log" 2>&1
(cd "$w/build"; sha256sum -c "$here/proofs/artifacts.sha256")
(cd "$c/build"; sha256sum -c "$here/proofs/core-artifacts.sha256")
"$DUNIT_LLVM_BIN/llvm-nm" --demangle "$w/build/lib/libQt6Qml.a" > "$w/archive-nm.txt"
if grep -E 'QV4::JIT::BaselineJIT|Yarr::jitCompile' "$w/archive-nm.txt"; then echo 'unexpected known JIT symbol' >&2; exit 1; fi
cp "$here/tests/"{qml_strict_main.cpp,build-witness.sh,live.py,dunit.toml,stage-app.sh} "$w/native-fixture/"
"$w/native-fixture/build-witness.sh" > "$w/native-fixture/build.log" 2>&1
(cd "$w/native-fixture"; sha256sum -c "$here/proofs/witness.sha256")
printf '%s\n' 'Fresh strict interpreter-only QtQml and ordinary witness matched all pinned binaries. Native acceptance must be run independently; no install performed.'
