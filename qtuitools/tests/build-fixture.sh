#!/bin/bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${CANDIDATE_DIR:?qualified QtBase}" "${UITOOLS_WORK:?qualified module}" "${QPA_LIB:?exact native QPA}" "${QPA_BRIDGE:?exact bridge}" "${DUNIT_OS_ROOT:?strict native SDK source}"
c=$(realpath "$CANDIDATE_DIR");w=$(realpath "$UITOOLS_WORK"); b="$c/build"; s="$w/build"; f="$w/fixture"
(cd "$b"; sha256sum -c "$here/../base-artifacts.sha256")
(cd "$s"; sha256sum -c "$here/../module-artifacts.sha256")
printf '%s  %s\n' c296b898122c4931fcf1beba97b1e13d441892650fc6474780a74e4b4024bfad "$QPA_LIB" 72440cc9b7e23e23ac7d6e5d51ea56482b4f70d639ddf6cb1c00076b585b946a "$QPA_BRIDGE" | sha256sum -c -
mkdir "$f"; cp "$here/qt_uitools.cpp" "$f/"
cp "$QPA_LIB" "$f/libqdunit_readback.a"; cp "$QPA_BRIDGE" "$f/libdunit_qpa_private.a"
cd "$f"
"$w/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit -D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_GUI_LIB -DQT_WIDGETS_LIB -DQT_UITOOLS_LIB -DQT_NO_DEBUG -I"$b/include" -I"$b/include/QtCore" -I"$b/include/QtGui" -I"$b/include/QtWidgets" -I"$s/include" -I"$s/include/QtUiTools" -I"$s/include/QtUiPlugin" -I"$c/source/mkspecs/dunit-clang" -std=c++20 -O2 -Wall -Wextra -Werror -c qt_uitools.cpp -o qt_uitools.o
resources=("$b"/src/widgets/CMakeFiles/Widgets_resources_*.dir/.qt/rcc/qrc_*init.cpp.o "$b"/src/gui/CMakeFiles/Gui_resources_*.dir/.qt/rcc/qrc_*init.cpp.o)
"$w/profile/dunit-runtime-cxx" qt_uitools.o "${resources[@]}" -Wl,--start-group libqdunit_readback.a libdunit_qpa_private.a "$s/lib/libQt6UiTools.a" "$b/lib/libQt6Widgets.a" "$b/lib/libQt6Gui.a" "$b/lib/libQt6Core.a" "$b/lib/libQt6BundledFreetype.a" "$b/lib/libQt6BundledHarfbuzz.a" "$b/lib/libQt6BundledLibpng.a" "$b/lib/libQt6BundledPcre2.a" "$b/lib/libQt6BundledZLIB.a" -Wl,--end-group -Wl,--no-undefined -o qt_uitools
python3 "$DUNIT_OS_ROOT/tools/check_userspace_elf.py" qt_uitools
printf '%s  %s\n' fcf871ba13de46489d400211611439888c329c81dcb09cd263ddde4aeab44540 qt_uitools | sha256sum -c -
