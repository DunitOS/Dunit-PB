#!/bin/bash
set -euo pipefail
w=$(cd "$(dirname "$0")/.." && pwd); b="$w/build"; p="$w/fixture"; cxx="$w/profile/dunit-runtime-cxx"; : "${DUNIT_LLVM_BIN:?}" "${DUNIT_STRICT_OS_ROOT:?}"
# Keep direct native compiler input/output roots restricted to this isolated project.
cd "$w"
inc=(-I"$b/include" -I"$b/include/QtCore" -I"$w/source/mkspecs/dunit-clang" -I"$w/source/src/3rdparty/double-conversion")
f=(-D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_NO_DEBUG -std=c++20 -O2 -Wall -Wextra -Werror)
"$cxx" --target=x86_64-unknown-dunit "${f[@]}" "${inc[@]}" -Dmain=qtcore_original_main -c "$p/qtcore_app.cpp" -o "$p/qtcore_app.o"
"$cxx" --target=x86_64-unknown-dunit "${f[@]}" "${inc[@]}" -c "$p/strict_main.cpp" -o "$p/strict_main.o"
"$cxx" "$p/qtcore_app.o" "$p/strict_main.o" "$b/lib/libQt6Core.a" "$b/lib/libQt6BundledPcre2.a" "$b/lib/libQt6BundledZLIB.a" -Wl,--no-undefined -o "$p/qtcore_strict"
python3 "$DUNIT_STRICT_OS_ROOT/tools/check_userspace_elf.py" "$p/qtcore_strict"
readelf -n "$p/qtcore_strict"
sha256sum "$p/qtcore_app.cpp" "$p/strict_main.cpp" "$p/qtcore_app.o" "$p/strict_main.o" "$p/qtcore_strict" "$b/lib/libQt6Core.a" "$b/lib/libQt6BundledPcre2.a" "$b/lib/libQt6BundledZLIB.a"
