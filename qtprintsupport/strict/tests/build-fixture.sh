#!/usr/bin/env bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${PRINT_WORK:?}" "${CANDIDATE_DIR:?}" "${QPA_LIB:?exact static modal-identity QPA}" "${QPA_BRIDGE:?exact qualified static bridge}" "${DUNIT_OS_ROOT:?}"
w=$(realpath "$PRINT_WORK"); c=$(realpath "$CANDIDATE_DIR"); b="$c/build"; s="$w/build"
printf '%s  %s\n' c296b898122c4931fcf1beba97b1e13d441892650fc6474780a74e4b4024bfad "$QPA_LIB" 72440cc9b7e23e23ac7d6e5d51ea56482b4f70d639ddf6cb1c00076b585b946a "$QPA_BRIDGE" | sha256sum -c -
(cd "$b"; sha256sum -c "$here/../../../qtquick/strict/proofs/base-artifacts.sha256")
(cd "$s"; sha256sum -c "$here/../module-artifacts.sha256")
mkdir "$w/fixture"; cp "$here/qt_print_fixture.cpp" "$w/fixture/"
cp "$QPA_LIB" "$w/fixture/libqdunit_modal-identity.a"; cp "$QPA_BRIDGE" "$w/fixture/libdunit_qpa_private.a"
cd "$w/fixture"
"$w/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit -D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_GUI_LIB -DQT_WIDGETS_LIB -DQT_PRINTSUPPORT_LIB -DQT_NO_DEBUG -I"$b/include" -I"$b/include/QtGui" -I"$b/include/QtCore" -I"$b/include/QtWidgets" -I"$s/include" -I"$s/include/QtPrintSupport" -I"$c/source/mkspecs/dunit-clang" -std=c++20 -O2 -Wall -Wextra -Werror -c qt_print_fixture.cpp -o qt_print_fixture.o
mapfile -t resource_rel < <(awk '{print $2}' "$here/../base-resources.sha256")
resources=(); for rel in "${resource_rel[@]}"; do resources+=("$b/$rel"); done
"$w/profile/dunit-runtime-cxx" qt_print_fixture.o "${resources[@]}" -Wl,--start-group libqdunit_modal-identity.a libdunit_qpa_private.a "$s/lib/libQt6PrintSupport.a" "$b/lib/libQt6Widgets.a" "$b/lib/libQt6Gui.a" "$b/lib/libQt6Core.a" "$b/lib/libQt6BundledFreetype.a" "$b/lib/libQt6BundledHarfbuzz.a" "$b/lib/libQt6BundledLibpng.a" "$b/lib/libQt6BundledPcre2.a" "$b/lib/libQt6BundledZLIB.a" -Wl,--end-group -Wl,--no-undefined -o qt_print_fixture
python3 "$DUNIT_OS_ROOT/tools/check_userspace_elf.py" qt_print_fixture
printf '%s  %s\n' b9856e25fe0d387ef0c67fe21b70530bcdc02aea92a286ba061f6b1750b53033 qt_print_fixture | sha256sum -c -
