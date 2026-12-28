#!/bin/bash
set -euo pipefail
: "${DUNIT_STRICT_OS_ROOT:?}" "${DUNIT_SYSROOT:?}" "${DUNIT_LLVM_BIN:?}" "${CMAKE_ABI_MODULES:?}"
w=$(cd "$(dirname "$0")/.." && pwd); p="$w/fixture"; b="$w/build"; pk="$w/runtime-packages"
python3 "$DUNIT_STRICT_OS_ROOT/tools/sdk/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$DUNIT_SYSROOT" --source-root "$w" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$pk/libcxx" --libcxxabi-package "$pk/libcxxabi" --libunwind-package "$pk/libunwind" --builtins-package "$pk/builtins" --output "$p/profile"
cxx="$p/profile/dunit-runtime-cxx"; inc=(-I"$b/include" -I"$b/include/QtCore" -I"$b/include/QtConcurrent" -I"$w/source/mkspecs/dunit-clang"); f=(-D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_NO_DEBUG -std=c++20 -O2 -Wall -Wextra -Werror)
"$cxx" --target=x86_64-unknown-dunit "${f[@]}" "${inc[@]}" -Dmain=qtcore_original_main -c "$p/parent.cpp" -o "$p/parent.o"
"$cxx" --target=x86_64-unknown-dunit "${f[@]}" "${inc[@]}" -Dmain=qtcore_original_main -DQT_CONCURRENT_LIB -c "$p/qt_concurrent_fixture.cpp" -o "$p/concurrent.o"
"$cxx" --target=x86_64-unknown-dunit "${f[@]}" "${inc[@]}" -c "$p/strict_main.cpp" -o "$p/strict_main.o"
"$cxx" --target=x86_64-unknown-dunit "${f[@]}" -c "$p/child.cpp" -o "$p/child.o"
"$cxx" "$p/child.o" -Wl,--no-undefined -o "$p/qprocess_child"
libs=("$b/lib/libQt6Core.a" "$b/lib/libQt6BundledPcre2.a" "$b/lib/libQt6BundledZLIB.a")
"$cxx" "$p/parent.o" "$p/strict_main.o" -Wl,--start-group "${libs[@]}" -Wl,--end-group -Wl,--no-undefined -o "$p/qprocess_parent"
"$cxx" "$p/concurrent.o" "$p/strict_main.o" -Wl,--start-group "$b/lib/libQt6Concurrent.a" "${libs[@]}" -Wl,--end-group -Wl,--no-undefined -o "$p/qt_concurrent_fixture"
python3 "$DUNIT_STRICT_OS_ROOT/tools/check_userspace_elf.py" "$p/qprocess_child" "$p/qprocess_parent" "$p/qt_concurrent_fixture"
