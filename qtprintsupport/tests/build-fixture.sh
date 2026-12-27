#!/usr/bin/env bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${PRINT_WORK:?}" "${CANDIDATE_DIR:?}" "${QPA_LIB:?exact static modal-identity QPA}" "${QPA_BRIDGE:?exact qualified static bridge}" "${DUNIT_OS_ROOT:?}"
w=$(realpath "$PRINT_WORK"); c=$(realpath "$CANDIDATE_DIR"); b="$c/build"; s="$w/build"
printf '%s  %s\n' 8a3048a6461d148ea29b4d32fcde18ac00017a7bb0c8c873e040ff7134f6eee7 "$QPA_LIB" 755afe71e8f212dcf8a8a119dd70cd81d21df63e5f6b8aaa64a81b3d3ac8a92d "$QPA_BRIDGE" | sha256sum -c -
mkdir "$w/fixture"; cp "$here/qt_print_fixture.cpp" "$w/fixture/"
cp "$QPA_LIB" "$w/fixture/libqdunit_modal-identity.a"; cp "$QPA_BRIDGE" "$w/fixture/libdunit_qpa_private.a"
cd "$w/fixture"
"$w/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit -D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_GUI_LIB -DQT_WIDGETS_LIB -DQT_PRINTSUPPORT_LIB -DQT_NO_DEBUG -I"$b/include" -I"$b/include/QtGui" -I"$b/include/QtCore" -I"$b/include/QtWidgets" -I"$s/include" -I"$s/include/QtPrintSupport" -I"$c/source/mkspecs/dunit-clang" -std=c++20 -O2 -Wall -Wextra -Werror -c qt_print_fixture.cpp -o qt_print_fixture.o
mapfile -t resource_rel < <(awk '{print $2}' "$here/../base-resources.sha256")
resources=(); for rel in "${resource_rel[@]}"; do resources+=("$b/$rel"); done
"$w/profile/dunit-runtime-cxx" qt_print_fixture.o "${resources[@]}" -Wl,--start-group libqdunit_modal-identity.a libdunit_qpa_private.a "$s/lib/libQt6PrintSupport.a" "$b/lib/libQt6Widgets.a" "$b/lib/libQt6Gui.a" "$b/lib/libQt6Core.a" "$b/lib/libQt6BundledFreetype.a" "$b/lib/libQt6BundledHarfbuzz.a" "$b/lib/libQt6BundledLibpng.a" "$b/lib/libQt6BundledPcre2.a" "$b/lib/libQt6BundledZLIB.a" -Wl,--end-group -Wl,--no-undefined -o qt_print_fixture
python3 "$DUNIT_OS_ROOT/tools/check_userspace_elf.py" qt_print_fixture
