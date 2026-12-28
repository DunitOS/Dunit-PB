#!/bin/bash
set -euo pipefail
: "${PROCESS_WORK:?exact feature-on candidate}" "${DUNIT_CXX_SDK:?}" "${DUNIT_SYSROOT:?}" "${DUNIT_CXX_RUNTIME_ROOT:?}" "${DUNIT_LLVM_BIN:?}" "${CMAKE_ABI_MODULES:?}" "${DUNIT_OS_ROOT:?}"
here=$(cd "$(dirname "$0")" && pwd);w=$(realpath "$PROCESS_WORK")
[ "$#" -eq 1 ];out=$(realpath -m "$1");[ ! -e "$out" ]
(cd "$w/build";sha256sum -c "$here/../recipe/qualified-core.sha256")
mkdir "$out";cp "$here/"{parent.cpp,child.cpp} "$out/"
python3 "$DUNIT_CXX_SDK/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$DUNIT_SYSROOT" --source-root "$w" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$DUNIT_CXX_RUNTIME_ROOT/libcxx" --libcxxabi-package "$DUNIT_CXX_RUNTIME_ROOT/libcxxabi" --libunwind-package "$DUNIT_CXX_RUNTIME_ROOT/libunwind" --builtins-package "$DUNIT_CXX_RUNTIME_ROOT/builtins" --output "$out/profile"
cd "$out";prof="$out/profile"
"$prof/dunit-runtime-cxx" --target=x86_64-unknown-dunit -D__dunit__=1 -D_GNU_SOURCE=1 -std=c++20 -O2 -Wall -Wextra -Werror -I"$w/build/include" -I"$w/build/include/QtCore" -I"$w/source/mkspecs/dunit-clang" -DQT_CORE_LIB -DQT_NO_DEBUG -c parent.cpp -o parent.o
"$prof/dunit-runtime-cxx" --target=x86_64-unknown-dunit -D__dunit__=1 -D_GNU_SOURCE=1 -std=c++20 -O2 -Wall -Wextra -Werror -c child.cpp -o child.o
"$prof/dunit-runtime-cxx" child.o -Wl,--no-undefined -o qprocess_child
"$prof/dunit-runtime-cxx" parent.o -Wl,--start-group "$w/build/lib/libQt6Core.a" "$w/build/lib/libQt6BundledPcre2.a" "$w/build/lib/libQt6BundledZLIB.a" -Wl,--end-group -Wl,--no-undefined -o qprocess_parent
python3 "$DUNIT_OS_ROOT/tools/check_userspace_elf.py" qprocess_child qprocess_parent
sha256sum -c <<'HASH'
657903223573181967ecc4462a487c2d16a340c5686a5f5a36d551e3c72c4677  qprocess_parent
dd3983eb1f02cc647814a365a50eff1e2da923766c00eda5940c2f1f08982e26  qprocess_child
HASH
