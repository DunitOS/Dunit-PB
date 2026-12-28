#!/usr/bin/env bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${CONTROLS_WORK:?}" "${CANDIDATE_DIR:?}" "${QPA_LIB:?exact stable modal identity QPA}" "${QPA_BRIDGE:?exact qualified bridge}" "${DUNIT_OS_ROOT:?}"
w=$(realpath "$CONTROLS_WORK"); c=$(realpath "$CANDIDATE_DIR"); b="$c/build"; s="$w/build"; f="$w/controls-fixture"
printf '%s  %s\n' c296b898122c4931fcf1beba97b1e13d441892650fc6474780a74e4b4024bfad "$QPA_LIB" 72440cc9b7e23e23ac7d6e5d51ea56482b4f70d639ddf6cb1c00076b585b946a "$QPA_BRIDGE" ae47357419dc913cc35322662e4854fc3def52eced04999e68688150c413a75c "$s/lib/libQt6Qml.a" | sha256sum -c -
(cd "$b"; sha256sum -c "$here/../base-libs.sha256"; sha256sum -c "$here/../base-resources.sha256")
(cd "$s"; sha256sum -c "$here/../quick-pinned.sha256"; sha256sum -c "$here/../controls-libs.sha256"; sha256sum -c "$here/../controls-resources.sha256")
mkdir -p "$f"; cp "$here/qt_controls_fixture.cpp" "$f/"
cp "$QPA_LIB" "$f/libqdunit_readback.a"; cp "$QPA_BRIDGE" "$f/libdunit_qpa_private.a"
cd "$f"
"$w/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit -D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_GUI_LIB -DQT_QML_LIB -DQT_QUICK_LIB -DQT_QUICKCONTROLS2_LIB -DQT_NO_DEBUG -I"$b/include" -I"$b/include/QtCore" -I"$b/include/QtGui" -I"$s/include" -I"$s/include/QtQml" -I"$s/include/QtQmlIntegration" -I"$s/include/QtQuick" -I"$s/include/QtQuickControls2" -I"$c/source/mkspecs/dunit-clang" -std=c++20 -O2 -Wall -Wextra -Werror -c qt_controls_fixture.cpp -o qt_controls_fixture.o
mapfile -t resource_rel < <(awk '$2 ~ /^src\/gui\//{print $2}' "$here/../base-resources.sha256")
resources=(); for rel in "${resource_rel[@]}"; do resources+=("$b/$rel"); done
resources+=("$s/src/qml/CMakeFiles/Qml_resources_1.dir/.qt/rcc/qrc_qmake_QML_init.cpp.o")
resources+=("$s/src/qmlmodels/CMakeFiles/QmlModels_resources_1.dir/.qt/rcc/qrc_qmake_QtQml_Models_init.cpp.o")
resources+=("$s/src/qmlmeta/CMakeFiles/QmlMeta_resources_1.dir/.qt/rcc/qrc_qmake_QtQml_init.cpp.o")
shopt -s nullglob
quick_resources=("$s"/src/quick/CMakeFiles/Quick_resources_*.dir/.qt/rcc/qrc_*_init.cpp.o)
[ "${#quick_resources[@]}" -eq 16 ]
resources+=("${quick_resources[@]}")
mapfile -t controls_resources < <(find "$s/src/quicklayouts" "$s/src/quicktemplates" "$s/src/quickcontrolsimpl" "$s/src/quickcontrols" -path '*resources_*.dir/.qt/rcc/qrc_*_init.cpp.o' -type f | sort)
[ "${#controls_resources[@]}" -eq 12 ]
resources+=("${controls_resources[@]}")
"$w/profile/dunit-runtime-cxx" qt_controls_fixture.o "${resources[@]}" -Wl,--start-group libqdunit_readback.a libdunit_qpa_private.a "$s/qml/QtQuick/libqtquick2plugin.a" "$s/qml/QtQml/libqmlplugin.a" "$s/qml/QtQml/Models/libmodelsplugin.a" "$s/qml/QtQuick/Layouts/libqquicklayoutsplugin.a" "$s/qml/QtQuick/Templates/libqtquicktemplates2plugin.a" "$s/qml/QtQuick/Controls/impl/libqtquickcontrols2implplugin.a" "$s/qml/QtQuick/Controls/libqtquickcontrols2plugin.a" "$s/qml/QtQuick/Controls/Basic/libqtquickcontrols2basicstyleplugin.a" "$s/qml/QtQuick/Controls/Basic/impl/libqtquickcontrols2basicstyleimplplugin.a" "$s/qml/QtQuick/Controls/Native/libqtquickcontrols2nativestyleplugin.a" "$s/lib/libQt6QuickControls2Native.a" "$s/lib/libQt6QuickLayouts.a" "$s/lib/libQt6QuickTemplates2.a" "$s/lib/libQt6QuickControls2Impl.a" "$s/lib/libQt6QuickControls2.a" "$s/lib/libQt6QuickControls2Basic.a" "$s/lib/libQt6QuickControls2BasicStyleImpl.a" "$s/lib/libQt6Quick.a" "$s/lib/libQt6QmlMeta.a" "$s/lib/libQt6QmlModels.a" "$s/lib/libQt6Qml.a" "$b/lib/libQt6Gui.a" "$b/lib/libQt6Core.a" "$b/lib/libQt6BundledFreetype.a" "$b/lib/libQt6BundledHarfbuzz.a" "$b/lib/libQt6BundledLibpng.a" "$b/lib/libQt6BundledPcre2.a" "$b/lib/libQt6BundledZLIB.a" -Wl,--end-group -Wl,--no-undefined -o qt_controls_fixture
python3 "$DUNIT_OS_ROOT/tools/check_userspace_elf.py" qt_controls_fixture
printf '%s  %s\n' ecb119d204db3bacda13717b29077188a6a75dbb8d223c3e72afe755027d13b2 qt_controls_fixture | sha256sum -c -
