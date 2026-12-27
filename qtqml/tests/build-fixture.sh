#!/usr/bin/env bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${QML_WORK:?}" "${CANDIDATE_DIR:?}" "${DUNIT_OS_ROOT:?}"
w=$(realpath "$QML_WORK"); c=$(realpath "$CANDIDATE_DIR"); s="$w/build"; b="$c/build"; f="$w/native-fixture"
mkdir -p "$f"
fixture=${QML_FIXTURE:-qjs_fixture}
case "$fixture" in qjs_fixture|qml_fixture) ;; *) exit 2;; esac
cp "$here/$fixture.cpp" "$f/"
cd "$f"
"$w/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit -D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_QML_LIB -DQT_NO_DEBUG -I"$b/include" -I"$b/include/QtCore" -I"$s/include" -I"$s/include/QtQml" -I"$s/include/QtQmlIntegration" -I"$c/source/mkspecs/dunit-clang" -std=c++20 -O2 -Wall -Wextra -Werror -c "$fixture.cpp" -o "$fixture.o"
"$w/profile/dunit-runtime-cxx" "$fixture.o" "$s/src/qml/CMakeFiles/Qml_resources_1.dir/.qt/rcc/qrc_qmake_QML_init.cpp.o" -Wl,--start-group "$s/lib/libQt6Qml.a" "$b/lib/libQt6Core.a" "$b/lib/libQt6BundledPcre2.a" "$b/lib/libQt6BundledZLIB.a" -Wl,--end-group -Wl,--no-undefined -o "$fixture"
python3 "$DUNIT_OS_ROOT/tools/check_userspace_elf.py" "$fixture"
