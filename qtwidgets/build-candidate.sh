#!/usr/bin/env bash
# Build the actual QtWidgets + Dunit QPA candidate from pinned sources.
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
export DUNIT_QT_COMPONENT=Widgets
sh "$here/../qtcore/build-candidate.sh"
"$here/../qtgui/qpa/build-candidate.sh"
work=$(realpath "$CANDIDATE_DIR")
ninja -C "$work/build" -j "${JOBS:-4}" Widgets_resources_1 Widgets_resources_2 Widgets_resources_3 Widgets_resources_4 Gui_resources_1 Gui_resources_2
cd "$work/build"
cp "$here/tests/qtwidgets_fixture.cpp" .
"$work/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit \
    -D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_GUI_LIB -DQT_WIDGETS_LIB -DQT_NO_DEBUG \
    -Iinclude -Iinclude/QtGui -Iinclude/QtCore -Iinclude/QtWidgets -I../source/mkspecs/dunit-clang \
    -std=c++20 -O2 -Wall -Wextra -Werror -c qtwidgets_fixture.cpp -o qtwidgets_fixture.o
# Exact generated static resource initializers from Qt's own build.
resources=(src/widgets/CMakeFiles/Widgets_resources_1.dir/.qt/rcc/qrc_qstyle_init.cpp.o
    src/widgets/CMakeFiles/Widgets_resources_2.dir/.qt/rcc/qrc_qstyle1_init.cpp.o
    src/widgets/CMakeFiles/Widgets_resources_3.dir/.qt/rcc/qrc_qstyle_fusion_init.cpp.o
    src/widgets/CMakeFiles/Widgets_resources_4.dir/.qt/rcc/qrc_qmessagebox_init.cpp.o
    src/gui/CMakeFiles/Gui_resources_1.dir/.qt/rcc/qrc_qpdf_init.cpp.o
    src/gui/CMakeFiles/Gui_resources_2.dir/.qt/rcc/qrc_gui_shaders_init.cpp.o)
"$work/profile/dunit-runtime-cxx" qtwidgets_fixture.o "${resources[@]}" -Wl,--start-group \
    plugins/platforms/libqdunit.a lib/libdunit_qpa_private.a lib/libQt6Widgets.a lib/libQt6Gui.a lib/libQt6Core.a \
    lib/libQt6BundledFreetype.a lib/libQt6BundledHarfbuzz.a lib/libQt6BundledLibpng.a lib/libQt6BundledPcre2.a lib/libQt6BundledZLIB.a \
    -Wl,--end-group -Wl,--no-undefined -o qtwidgets_fixture
sha256sum lib/libQt6Widgets.a "${resources[@]}" qtwidgets_fixture > "$work/widgets-artifacts.sha256"
