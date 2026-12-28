#!/usr/bin/env bash
# Requires the already qualified exact QtBase 6.12.1 static build.
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${CANDIDATE_DIR:?qualified QtBase candidate}"
: "${DUNIT_CXX_SDK:?}"; : "${DUNIT_SYSROOT:?}"; : "${DUNIT_CXX_RUNTIME_ROOT:?}"
: "${DUNIT_LLVM_BIN:?}"; : "${CMAKE_ABI_MODULES:?}"; : "${CMAKE:?}"
: "${SVG_WORK:?new separate module child directory under candidate build}"
: "${QT_SVG_SRC:?official QtSvg 6.12.1 source tarball}"
QT_SVG_SRC=$(realpath "$QT_SVG_SRC")
c=$(realpath "$CANDIDATE_DIR"); w=$(realpath -m "$SVG_WORK")
case "$w/" in "$c/build/"*) ;; *) echo 'module directory must lie under exact QtBase input root'; exit 2;; esac
[ ! -e "$w" ]
[[ "${DUNIT_QT_CORE_PROFILE:-legacy}" == legacy || "${DUNIT_QT_CORE_PROFILE:-legacy}" == combined ]]
verify_base() {
  if [ "${DUNIT_QT_CORE_PROFILE:-legacy}" = combined ]; then
    (cd "$c/build"; sha256sum -c "$here/../qtquick/combined/base-artifacts.sha256"; sha256sum -c "$here/../qtquick/combined/base-resources.sha256")
  else
    (cd "$c/build"; sha256sum -c "$here/base-libs.sha256"; sha256sum -c "$here/base-resources.sha256")
  fi
}
verify_base
mkdir -p "$w/source" "$w/build"
printf '%s  %s\n' 6a7157a9a0556a129ae6582c7fbe57a0d6c0b83083cfcbd38d5d4a93b30c46e1 "$QT_SVG_SRC" | sha256sum -c -
tar -xJf "$QT_SVG_SRC" --strip-components=1 -C "$w/source"
(cd "$w/source"; patch -p1 < "$here/patches/0001-dunit-qualified-cxx-static.patch")
python3 "$DUNIT_CXX_SDK/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$DUNIT_SYSROOT" --source-root "$c" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$DUNIT_CXX_RUNTIME_ROOT/libcxx" --libcxxabi-package "$DUNIT_CXX_RUNTIME_ROOT/libcxxabi" --libunwind-package "$DUNIT_CXX_RUNTIME_ROOT/libunwind" --builtins-package "$DUNIT_CXX_RUNTIME_ROOT/builtins" --output "$w/profile"
args=(); for d in "$c"/build/lib/cmake/Qt6*; do [ ! -f "$d/$(basename "$d")Config.cmake" ] || args+=("-D$(basename "$d")_DIR=$d"); done
"$CMAKE" -S "$w/source" -B "$w/build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$w/profile/toolchain-runtime.cmake" "${args[@]}" -DCMAKE_PREFIX_PATH="$c/build" -DQT_HOST_PATH="$c/host/host-prefix" -DQT_BUILD_TESTS=OFF -DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_TOOLS_BY_DEFAULT=OFF -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DCMAKE_NO_SYSTEM_FROM_IMPORTED=TRUE
"$CMAKE" --build "$w/build" -j2
verify_base
(cd "$w/build"; sha256sum lib/libQt6Svg.a lib/libQt6SvgWidgets.a plugins/imageformats/libqsvg.a plugins/iconengines/libqsvgicon.a)
