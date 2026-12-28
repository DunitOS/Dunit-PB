#!/bin/bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${CANDIDATE_DIR:?qualified strict Process+Concurrent GUI base}" "${PRIOR_QUICK_WORK:?qualified prior QtDeclarative source and host build tooling}" "${COMBINED_WORK:?fresh nested build}" "${DUNIT_CXX_SDK:?}" "${DUNIT_SYSROOT:?}" "${DUNIT_CXX_RUNTIME_ROOT:?}" "${DUNIT_LLVM_BIN:?}" "${CMAKE_ABI_MODULES:?}" "${CMAKE:?}"
c=$(realpath "$CANDIDATE_DIR"); w=$(realpath -m "$COMBINED_WORK"); p=$(realpath "$PRIOR_QUICK_WORK")
[[ "$(dirname "$w")" == "$c/build" && ! -e "$w" ]]
(cd "$c/build"; sha256sum -c "$here/base-artifacts.sha256")
printf '%s  %s\n' 4c018503f82c25b84898206260c2347ff4b5e54f61a284d550953e2e30b3a138 "$DUNIT_SYSROOT/lib/libc.a" | sha256sum -c -
for dir in source host-ext; do
 expected=$(awk -v d="$dir" '$2==d {print $1}' "$here/source-tree-pins.sha256")
 actual=$(cd "$p/$dir"; find . -type f -print0 | LC_ALL=C sort -z | xargs -0 sha256sum | sha256sum | cut -d' ' -f1)
 [ "$actual" = "$expected" ] || exit 2
 expected=$(awk -v d="$dir" '$2==d {print $1}' "$here/symlink-tree-pins.sha256")
 actual=$(cd "$p/$dir"; find . -type l -printf '%p\t%l\n' | LC_ALL=C sort | sha256sum | cut -d' ' -f1)
 [ "$actual" = "$expected" ] || exit 2
done
mkdir "$w";cp -a "$p/source" "$w/source";cp -a "$p/host-ext" "$w/host-ext"
python3 "$DUNIT_CXX_SDK/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$DUNIT_SYSROOT" --source-root "$c" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$DUNIT_CXX_RUNTIME_ROOT/libcxx" --libcxxabi-package "$DUNIT_CXX_RUNTIME_ROOT/libcxxabi" --libunwind-package "$DUNIT_CXX_RUNTIME_ROOT/libunwind" --builtins-package "$DUNIT_CXX_RUNTIME_ROOT/builtins" --output "$w/profile"
export LD_LIBRARY_PATH="$w/host-ext/lib"
args=(); for d in "$c"/build/lib/cmake/Qt6*; do [ ! -f "$d/$(basename "$d")Config.cmake" ] || args+=("-D$(basename "$d")_DIR=$d"); done
"$CMAKE" -S "$w/source" -B "$w/build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$w/profile/toolchain-runtime.cmake" "${args[@]}" -DCMAKE_PREFIX_PATH="$c/build" -DQT_HOST_PATH="$w/host-ext" -DQT_HOST_PATH_CMAKE_DIR="$w/host-ext/lib/cmake" -DQt6QmlTools_DIR="$w/host-ext/lib/cmake/Qt6QmlTools" -DQt6ShaderToolsTools_DIR="$w/host-ext/lib/cmake/Qt6ShaderToolsTools" -DQT_BUILD_TESTS=OFF -DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_TOOLS_BY_DEFAULT=OFF -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DCMAKE_NO_SYSTEM_FROM_IMPORTED=TRUE -DBUILD_WITH_PCH=OFF -DQT_GENERATE_SBOM=OFF -DFEATURE_qml_jit=OFF -DFEATURE_qml_network=OFF -DFEATURE_qml_debug=OFF -DFEATURE_qml_labs=OFF -DFEATURE_qml_worker_script=OFF -DFEATURE_qml_type_loader_thread=OFF -DFEATURE_qml_designsupport=OFF -DFEATURE_quick_animatedimage=OFF -DFEATURE_quick_canvas=OFF -DFEATURE_quick_designer=OFF -DFEATURE_quick_dialogs=OFF -DFEATURE_quick_particles=OFF -DFEATURE_quick_shadereffect=OFF -DFEATURE_quick_sprite=OFF -DFEATURE_quick_draganddrop=OFF -DFEATURE_quickcontrols2_basic=ON -DFEATURE_quickcontrols2_fusion=OFF -DFEATURE_quickcontrols2_fluentwinui3=OFF -DFEATURE_quickcontrols2_imagine=OFF -DFEATURE_quickcontrols2_material=OFF -DFEATURE_quickcontrols2_universal=OFF -DFEATURE_quickcontrols2_stylekit=OFF -DFEATURE_quickcontrols2_macos=OFF -DFEATURE_quickcontrols2_ios=OFF -DFEATURE_quickcontrols2_windows=OFF
mkdir -p "$w/build/src/qml/"{compiler,jsruntime,memory,qml,qmldirparser,Qml_autogen/include,.generated/release}
mkdir -p "$w/build/src/qmlmodels/"{modelsplugin,QmlModels}_autogen/include "$w/build/src/qmlmeta/"{qmlplugin,QmlMeta}_autogen/include "$w/build/src/quick/"{qtquick2plugin,Quick}_autogen/include
python3 "$here/../../qtquickcontrols/prepare-autogen.py" "$w"
resources=();for i in {1..16}; do resources+=("Quick_resources_$i"); done
"$CMAKE" --build "$w/build" --target Qml Qml_resources_1 Quick qtquick2plugin qmlplugin modelsplugin "${resources[@]}" QuickLayouts qquicklayoutsplugin QuickTemplates2 qtquicktemplates2plugin QuickControls2Impl qtquickcontrols2implplugin QuickControls2 qtquickcontrols2plugin QuickControls2Basic qtquickcontrols2basicstyleplugin QuickControls2BasicStyleImpl qtquickcontrols2basicstyleimplplugin QuickControls2Native qtquickcontrols2nativestyleplugin -j2
(cd "$c/build"; sha256sum -c "$here/base-artifacts.sha256")

(cd "$w/build"; sha256sum -c "$here/fresh-artifacts.sha256")
