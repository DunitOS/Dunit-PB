#!/bin/bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${CANDIDATE_DIR:?qualified strict QtBase}" "${UITOOLS_WORK:?fresh module work directory beneath build}" "${QT_TOOLS_SRC:?official source archive}" "${DUNIT_CXX_SDK:?}" "${DUNIT_SYSROOT:?}" "${DUNIT_CXX_RUNTIME_ROOT:?}" "${DUNIT_LLVM_BIN:?}" "${CMAKE_ABI_MODULES:?}" "${CMAKE:?}"
c=$(realpath "$CANDIDATE_DIR"); w=$(realpath -m "$UITOOLS_WORK"); t=$(realpath "$QT_TOOLS_SRC")
[[ "$(dirname "$w")" == "$c/build" && ! -e "$w" ]]
printf '%s  %s\n' 0d3d1a7eba32d1477f36211fb527c2c75f60cb10f3ddc41fdb804fd94147b640 "$t" 4c018503f82c25b84898206260c2347ff4b5e54f61a284d550953e2e30b3a138 "$DUNIT_SYSROOT/lib/libc.a" | sha256sum -c -
[[ "${DUNIT_QT_CORE_PROFILE:-legacy}" == legacy || "${DUNIT_QT_CORE_PROFILE:-legacy}" == combined ]]
verify_base() {
  if [ "${DUNIT_QT_CORE_PROFILE:-legacy}" = combined ]; then
    (cd "$c/build"; sha256sum -c "$here/../qtquick/combined/base-artifacts.sha256"; sha256sum -c "$here/../qtquick/combined/base-resources.sha256")
  else
    (cd "$c/build"; sha256sum -c "$here/base-artifacts.sha256")
  fi
}
verify_base
mkdir -p "$w/source" "$w/build"
tar xf "$t" --strip-components=1 -C "$w/source" qttools-everywhere-src-6.12.1/.cmake.conf qttools-everywhere-src-6.12.1/src/uiplugin qttools-everywhere-src-6.12.1/src/uitools qttools-everywhere-src-6.12.1/src/designer/src/lib/uilib qttools-everywhere-src-6.12.1/LICENSES
cp "$here/module/CMakeLists.txt" "$w/source/"
cp "$here/module/src-CMakeLists.txt" "$w/source/src/CMakeLists.txt"
(cd "$w/source"; patch -p1 < "$here/patches/0001-dunit-static-exceptions.patch")
python3 "$DUNIT_CXX_SDK/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$DUNIT_SYSROOT" --source-root "$c" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$DUNIT_CXX_RUNTIME_ROOT/libcxx" --libcxxabi-package "$DUNIT_CXX_RUNTIME_ROOT/libcxxabi" --libunwind-package "$DUNIT_CXX_RUNTIME_ROOT/libunwind" --builtins-package "$DUNIT_CXX_RUNTIME_ROOT/builtins" --output "$w/profile"
args=(); for d in "$c"/build/lib/cmake/Qt6*; do [ ! -f "$d/$(basename "$d")Config.cmake" ] || args+=("-D$(basename "$d")_DIR=$d"); done
"$CMAKE" -S "$w/source" -B "$w/build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$w/profile/toolchain-runtime.cmake" "${args[@]}" -DCMAKE_PREFIX_PATH="$c/build" -DQT_HOST_PATH="$c/host/host-prefix" -DQT_BUILD_TESTS=OFF -DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_TOOLS_BY_DEFAULT=OFF -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DCMAKE_NO_SYSTEM_FROM_IMPORTED=TRUE -DBUILD_WITH_PCH=OFF -DQT_GENERATE_SBOM=OFF
"$CMAKE" --build "$w/build" -j2
(cd "$w/build"; sha256sum -c "$here/module-artifacts.sha256")
verify_base
