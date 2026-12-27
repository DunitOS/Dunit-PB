#!/usr/bin/env bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${CANDIDATE_DIR:?qualified exact QtBase}" "${WEBP_WORK:?new module work directory beneath candidate build}" "${DUNIT_OS_ROOT:?DunitOS checkout}"
: "${DUNIT_CXX_SDK:?}" "${DUNIT_SYSROOT:?}" "${DUNIT_CXX_RUNTIME_ROOT:?}" "${DUNIT_LLVM_BIN:?}" "${CMAKE_ABI_MODULES:?}" "${CMAKE:?}"
: "${QT_IMAGEFORMATS_SRC:?official QtImageFormats 6.12.1 source tarball}"
QT_IMAGEFORMATS_SRC=$(realpath "$QT_IMAGEFORMATS_SRC")
c=$(realpath "$CANDIDATE_DIR"); w=$(realpath -m "$WEBP_WORK"); os=$(realpath "$DUNIT_OS_ROOT")
case "$w/" in "$c/build/"*) ;; *) exit 2;; esac; [ ! -e "$w" ]
(cd "$c/build"; sha256sum -c "$here/base-libs.sha256")
mkdir -p "$w/source" "$w/build"
printf '%s  %s\n' 20a40732228cf0734c5b2335d4a816c1cab97dcdcc6d13073c0b1065e1c6c608 "$QT_IMAGEFORMATS_SRC" | sha256sum -c -
tar -xJf "$QT_IMAGEFORMATS_SRC" --strip-components=1 -C "$w/source"
(cd "$w/source"; patch -p1 < "$here/patches/0001-dunit-native-webp-plugin.patch")
python3 "$DUNIT_CXX_SDK/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$DUNIT_SYSROOT" --source-root "$c" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$DUNIT_CXX_RUNTIME_ROOT/libcxx" --libcxxabi-package "$DUNIT_CXX_RUNTIME_ROOT/libcxxabi" --libunwind-package "$DUNIT_CXX_RUNTIME_ROOT/libunwind" --builtins-package "$DUNIT_CXX_RUNTIME_ROOT/builtins" --output "$w/profile"
args=(); for d in "$c"/build/lib/cmake/Qt6*; do [ ! -f "$d/$(basename "$d")Config.cmake" ] || args+=("-D$(basename "$d")_DIR=$d"); done
"$CMAKE" -S "$w/source" -B "$w/build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$w/profile/toolchain-runtime.cmake" "${args[@]}" -DCMAKE_PREFIX_PATH="$c/build" -DQT_HOST_PATH="$c/host/host-prefix" -DQT_BUILD_TESTS=OFF -DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_TOOLS_BY_DEFAULT=OFF -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DCMAKE_NO_SYSTEM_FROM_IMPORTED=TRUE -DBUILD_WITH_PCH=OFF -DQT_GENERATE_SBOM=OFF -DFEATURE_tiff=OFF -DFEATURE_system_tiff=OFF -DFEATURE_webp=ON -DFEATURE_system_webp=OFF -DFEATURE_mng=OFF -DFEATURE_jasper=OFF
# Target-only build omits other format plugins. Create empty include directories
# before AUTOMOC's native predefs scan (never substitute generated files).
mkdir -p "$w/build/include" "$w/build/src/plugins/imageformats/webp/QWebpPlugin_autogen/include"
"$CMAKE" --build "$w/build" --target QWebpPlugin -j2
b="$c/build";s="$w/build"; mkdir "$w/fixture"; cp "$here/tests/qt_webp_fixture.cpp" "$w/fixture/"
cd "$w/fixture"
"$w/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit -D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_GUI_LIB -DQT_NO_DEBUG -I"$b/include" -I"$b/include/QtCore" -I"$b/include/QtGui" -I"$c/source/mkspecs/dunit-clang" -std=c++20 -O2 -Wall -Wextra -Werror -c qt_webp_fixture.cpp -o qt_webp_fixture.o
mapfile -t resource_rel < <(awk '$2 ~ /^src\/gui\/.*_init.cpp.o$/{print $2}' "$here/base-libs.sha256")
resources=();for rel in "${resource_rel[@]}";do resources+=("$b/$rel");done
"$w/profile/dunit-runtime-cxx" qt_webp_fixture.o "${resources[@]}" -Wl,--start-group "$s/plugins/imageformats/libqwebp.a" "$b/lib/libQt6Gui.a" "$b/lib/libQt6Core.a" "$b/lib/libQt6BundledFreetype.a" "$b/lib/libQt6BundledHarfbuzz.a" "$b/lib/libQt6BundledLibpng.a" "$b/lib/libQt6BundledPcre2.a" "$b/lib/libQt6BundledZLIB.a" -Wl,--end-group -Wl,--no-undefined -o qt_webp_fixture
python3 "$os/tools/check_userspace_elf.py" qt_webp_fixture
