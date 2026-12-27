#!/usr/bin/env bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${CANDIDATE_DIR:?qualified exact QtBase}" "${POOL_WORK:?new module work directory beneath candidate build}" "${DUNIT_OS_ROOT:?DunitOS checkout}"
: "${DUNIT_CXX_SDK:?}" "${DUNIT_SYSROOT:?}" "${DUNIT_CXX_RUNTIME_ROOT:?}" "${DUNIT_LLVM_BIN:?}" "${CMAKE_ABI_MODULES:?}"
c=$(realpath "$CANDIDATE_DIR"); w=$(realpath -m "$POOL_WORK"); os=$(realpath "$DUNIT_OS_ROOT")
case "$w/" in "$c/build/"*) ;; *) exit 2;; esac; [ ! -e "$w" ]
(cd "$c/build"; sha256sum -c "$here/base-core.sha256")
mkdir -p "$w/fixture"
python3 "$DUNIT_CXX_SDK/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$DUNIT_SYSROOT" --source-root "$c" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$DUNIT_CXX_RUNTIME_ROOT/libcxx" --libcxxabi-package "$DUNIT_CXX_RUNTIME_ROOT/libcxxabi" --libunwind-package "$DUNIT_CXX_RUNTIME_ROOT/libunwind" --builtins-package "$DUNIT_CXX_RUNTIME_ROOT/builtins" --output "$w/profile"
b="$c/build"; cp "$here/tests/qt_threadpool_fixture.cpp" "$w/fixture/"
cd "$w/fixture"
"$w/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit -D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_NO_DEBUG -I"$b/include" -I"$b/include/QtCore" -I"$c/source/mkspecs/dunit-clang" -std=c++20 -O2 -Wall -Wextra -Werror -c qt_threadpool_fixture.cpp -o qt_threadpool_fixture.o
"$w/profile/dunit-runtime-cxx" qt_threadpool_fixture.o -Wl,--start-group "$b/lib/libQt6Core.a" "$b/lib/libQt6BundledPcre2.a" "$b/lib/libQt6BundledZLIB.a" -Wl,--end-group -Wl,--no-undefined -o qt_threadpool_fixture
python3 "$os/tools/check_userspace_elf.py" qt_threadpool_fixture
