#!/bin/bash
set -euo pipefail
w=$(cd "$(dirname "$0")/.." && pwd); b="$w/build"; p="$w/fixture"; cxx="$w/profile/dunit-runtime-cxx"; : "${DUNIT_STRICT_OS_ROOT:?}"
cd "$w"
inc=(-I"$b/include" -I"$b/include/QtCore" -I"$w/source/mkspecs/dunit-clang" -I"$w/source/src/3rdparty/double-conversion")
f=(-D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_NO_DEBUG -std=c++20 -O2 -Wall -Wextra -Werror)
"$cxx" --target=x86_64-unknown-dunit "${f[@]}" "${inc[@]}" -c "$p/random_main.cpp" -o "$p/random_main.o"
"$cxx" "$p/random_main.o" "$b/lib/libQt6Core.a" "$b/lib/libQt6BundledPcre2.a" "$b/lib/libQt6BundledZLIB.a" -Wl,--no-undefined -o "$p/qt_random_strict"
python3 "$DUNIT_STRICT_OS_ROOT/tools/check_userspace_elf.py" "$p/qt_random_strict"
readelf -n "$p/qt_random_strict"
sha256sum "$p/random_main.cpp" "$p/random_main.o" "$p/qt_random_strict"
