#!/usr/bin/env bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${QUICK_WORK:?}" "${CANDIDATE_DIR:?}" "${QPA_LIB:?exact stable modal identity QPA}" "${QPA_BRIDGE:?exact qualified bridge}" "${DUNIT_OS_ROOT:?}"
w=$(realpath "$QUICK_WORK"); c=$(realpath "$CANDIDATE_DIR"); b="$c/build"; s="$w/build"; f="$w/quick-fixture"
printf '%s  %s\n' 8a3048a6461d148ea29b4d32fcde18ac00017a7bb0c8c873e040ff7134f6eee7 "$QPA_LIB" 755afe71e8f212dcf8a8a119dd70cd81d21df63e5f6b8aaa64a81b3d3ac8a92d "$QPA_BRIDGE" d1cbfd7269a59abfa4bb30afb68f4f85f9e2269f3a0230391110e5c22e3868e6 "$s/lib/libQt6Qml.a" | sha256sum -c -
mkdir -p "$f"; cp "$here/qt_quick_fixture.cpp" "$f/"
cp "$QPA_LIB" "$f/libqdunit_modal-identity.a"; cp "$QPA_BRIDGE" "$f/libdunit_qpa_private.a"
cd "$f"
"$w/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit -D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_GUI_LIB -DQT_QML_LIB -DQT_QUICK_LIB -DQT_NO_DEBUG -I"$b/include" -I"$b/include/QtCore" -I"$b/include/QtGui" -I"$s/include" -I"$s/include/QtQml" -I"$s/include/QtQmlIntegration" -I"$s/include/QtQuick" -I"$c/source/mkspecs/dunit-clang" -std=c++20 -O2 -Wall -Wextra -Werror -c qt_quick_fixture.cpp -o qt_quick_fixture.o
mapfile -t resource_rel < <(awk '$2 ~ /^src\/gui\//{print $2}' "$here/../base-resources.sha256")
resources=(); for rel in "${resource_rel[@]}"; do resources+=("$b/$rel"); done
resources+=("$s/src/qml/CMakeFiles/Qml_resources_1.dir/.qt/rcc/qrc_qmake_QML_init.cpp.o")
resources+=("$s/src/qmlmodels/CMakeFiles/QmlModels_resources_1.dir/.qt/rcc/qrc_qmake_QtQml_Models_init.cpp.o")
resources+=("$s/src/qmlmeta/CMakeFiles/QmlMeta_resources_1.dir/.qt/rcc/qrc_qmake_QtQml_init.cpp.o")
shopt -s nullglob
quick_resources=("$s"/src/quick/CMakeFiles/Quick_resources_*.dir/.qt/rcc/qrc_*_init.cpp.o)
[ "${#quick_resources[@]}" -eq 16 ]
resources+=("${quick_resources[@]}")
"$w/profile/dunit-runtime-cxx" qt_quick_fixture.o "${resources[@]}" -Wl,--start-group libqdunit_modal-identity.a libdunit_qpa_private.a "$s/qml/QtQuick/libqtquick2plugin.a" "$s/qml/QtQml/libqmlplugin.a" "$s/qml/QtQml/Models/libmodelsplugin.a" "$s/lib/libQt6Quick.a" "$s/lib/libQt6QmlMeta.a" "$s/lib/libQt6QmlModels.a" "$s/lib/libQt6Qml.a" "$b/lib/libQt6Gui.a" "$b/lib/libQt6Core.a" "$b/lib/libQt6BundledFreetype.a" "$b/lib/libQt6BundledHarfbuzz.a" "$b/lib/libQt6BundledLibpng.a" "$b/lib/libQt6BundledPcre2.a" "$b/lib/libQt6BundledZLIB.a" -Wl,--end-group -Wl,--no-undefined -o qt_quick_fixture
python3 "$DUNIT_OS_ROOT/tools/check_userspace_elf.py" qt_quick_fixture
