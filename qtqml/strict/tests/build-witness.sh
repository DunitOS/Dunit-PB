#!/bin/bash
set -euo pipefail
f=$(cd "$(dirname "$0")" && pwd); w=$(cd "$f/.." && pwd); c=$(cd "$w/../.." && pwd); s="$w/build"; b="$c/build"; : "${DUNIT_STRICT_OS_ROOT:?}" "${DUNIT_LLVM_BIN:?}"; cd "$f"
"$w/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit -D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_QML_LIB -DQT_NO_DEBUG -I"$b/include" -I"$b/include/QtCore" -I"$s/include" -I"$s/include/QtQml" -I"$s/include/QtQmlIntegration" -I"$c/source/mkspecs/dunit-clang" -std=c++20 -O2 -Wall -Wextra -Werror -c qml_strict_main.cpp -o qml_strict_main.o
"$w/profile/dunit-runtime-cxx" qml_strict_main.o "$s/src/qml/CMakeFiles/Qml_resources_1.dir/.qt/rcc/qrc_qmake_QML_init.cpp.o" -Wl,--start-group "$s/lib/libQt6Qml.a" "$b/lib/libQt6Core.a" "$b/lib/libQt6BundledPcre2.a" "$b/lib/libQt6BundledZLIB.a" -Wl,--end-group -Wl,--no-undefined -o qml_strict_main
python3 "$DUNIT_STRICT_OS_ROOT/tools/check_userspace_elf.py" qml_strict_main
readelf -n qml_strict_main; readelf -d qml_strict_main
sha256sum qml_strict_main.cpp qml_strict_main.o qml_strict_main "$s/lib/libQt6Qml.a" "$s/src/qml/CMakeFiles/Qml_resources_1.dir/.qt/rcc/qrc_qmake_QML_init.cpp.o" "$b/lib/libQt6Core.a" "$b/lib/libQt6BundledPcre2.a" "$b/lib/libQt6BundledZLIB.a"
