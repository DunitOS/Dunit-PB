#!/usr/bin/env bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${CANDIDATE_DIR:?qualified exact QtBase}" "${XML_WORK:?new module work directory beneath candidate build}" "${DUNIT_OS_ROOT:?DunitOS checkout}"
: "${DUNIT_CXX_SDK:?}" "${DUNIT_SYSROOT:?}" "${DUNIT_CXX_RUNTIME_ROOT:?}" "${DUNIT_LLVM_BIN:?}" "${CMAKE_ABI_MODULES:?}" "${CMAKE:?}"
c=$(realpath "$CANDIDATE_DIR"); w=$(realpath -m "$XML_WORK"); os=$(realpath "$DUNIT_OS_ROOT")
case "$w/" in "$c/build/"*) ;; *) exit 2;; esac; [ ! -e "$w" ]
[[ "${DUNIT_QT_CORE_PROFILE:-legacy}" == legacy || "${DUNIT_QT_CORE_PROFILE:-legacy}" == combined ]]
base_pins=base-core.sha256
if [ "${DUNIT_QT_CORE_PROFILE:-legacy}" = combined ]; then base_pins=combined-base-core.sha256; fi
(cd "$c/build"; sha256sum -c "$here/$base_pins")
(cd "$c/source"; sha256sum -c "$here/qt-source.sha256")
mkdir -p "$w/source/src" "$w/build"
cp -a "$c/source/src/xml" "$w/source/src/"; cp "$c/source/.cmake.conf" "$w/source/"
cp "$here/module/CMakeLists.txt" "$w/source/"; cp "$here/module/src-CMakeLists.txt" "$w/source/src/CMakeLists.txt"
(cd "$w/source"; patch -p1 < "$here/patches/0001-dunit-native-xml.patch")
python3 "$DUNIT_CXX_SDK/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$DUNIT_SYSROOT" --source-root "$c" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$DUNIT_CXX_RUNTIME_ROOT/libcxx" --libcxxabi-package "$DUNIT_CXX_RUNTIME_ROOT/libcxxabi" --libunwind-package "$DUNIT_CXX_RUNTIME_ROOT/libunwind" --builtins-package "$DUNIT_CXX_RUNTIME_ROOT/builtins" --output "$w/profile"
args=(); for d in "$c"/build/lib/cmake/Qt6*; do [ ! -f "$d/$(basename "$d")Config.cmake" ] || args+=("-D$(basename "$d")_DIR=$d"); done
"$CMAKE" -S "$w/source" -B "$w/build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$w/profile/toolchain-runtime.cmake" "${args[@]}" -DCMAKE_PREFIX_PATH="$c/build" -DQT_HOST_PATH="$c/host/host-prefix" -DQT_BUILD_TESTS=OFF -DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_TOOLS_BY_DEFAULT=OFF -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DCMAKE_NO_SYSTEM_FROM_IMPORTED=TRUE -DBUILD_WITH_PCH=OFF -DQT_GENERATE_SBOM=OFF -DFEATURE_dom=ON
"$CMAKE" --build "$w/build" -j2
b="$c/build"; s="$w/build"; mkdir "$w/fixture"; cp "$here/tests/qt_xml_fixture.cpp" "$w/fixture/"
cd "$w/fixture"
"$w/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit -D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_XML_LIB -DQT_NO_DEBUG -I"$b/include" -I"$b/include/QtCore" -I"$s/include" -I"$s/include/QtXml" -I"$c/source/mkspecs/dunit-clang" -std=c++20 -O2 -Wall -Wextra -Werror -c qt_xml_fixture.cpp -o qt_xml_fixture.o
"$w/profile/dunit-runtime-cxx" qt_xml_fixture.o -Wl,--start-group "$s/lib/libQt6Xml.a" "$b/lib/libQt6Core.a" "$b/lib/libQt6BundledPcre2.a" "$b/lib/libQt6BundledZLIB.a" -Wl,--end-group -Wl,--no-undefined -o qt_xml_fixture
python3 "$os/tools/check_userspace_elf.py" qt_xml_fixture

(cd "$c/build"; sha256sum -c "$here/$base_pins")
