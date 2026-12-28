#!/bin/bash
set -euo pipefail
c=$(realpath "$1"); w=$(realpath "$2"); os=$(realpath "$3"); b="$w/build"
cd "$w/fixture"
target=("$w/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit -D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_NO_DEBUG -I"$b/include" -I"$b/include/QtCore" -I"$w/mkspecs/dunit-clang" -std=c++20 -O2 -Wall -Wextra)
"${target[@]}" -DQT_CONCURRENT_LIB -I"$b/include/QtConcurrent" -Werror -c qt_concurrent_fixture.cpp -o qt_concurrent_fixture.o
"$w/profile/dunit-runtime-cxx" qt_concurrent_fixture.o -Wl,--start-group "$b/lib/libQt6Concurrent.a" "$b/lib/libQt6Core.a" "$b/lib/libQt6BundledPcre2.a" "$b/lib/libQt6BundledZLIB.a" -Wl,--end-group -Wl,--no-undefined -o qt_concurrent_fixture
"${target[@]}" -I"$w/fixture/thirdparty" -c qtcore_app.cpp -o qtcore_app.o
"$w/profile/dunit-runtime-cxx" qtcore_app.o -Wl,--start-group "$b/lib/libQt6Core.a" "$b/lib/libQt6BundledPcre2.a" "$b/lib/libQt6BundledZLIB.a" -Wl,--end-group -Wl,--no-undefined -o qtcore_app
python3 "$os/tools/check_userspace_elf.py" qt_concurrent_fixture
python3 "$os/tools/check_userspace_elf.py" qtcore_app
