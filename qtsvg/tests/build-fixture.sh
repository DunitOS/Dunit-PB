#!/usr/bin/env bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${SVG_WORK:?}"; : "${CANDIDATE_DIR:?}"
: "${QPA_LIB:?exact previously qualified static QPA archive}"; : "${QPA_BRIDGE:?exact qualified static QPA bridge}"
w=$(realpath "$SVG_WORK"); c=$(realpath "$CANDIDATE_DIR"); b="$c/build"; s="$w/build"
printf '%s  %s\n' 6d2082fcc0054699660552e35b555ed5bb42308e49602bcfec23380c838a9704 "$QPA_LIB" 00264e58c73ec1ac04742e0c6a0eb39995d7c92d874fbdaa594bc6887691f547 "$QPA_BRIDGE" | sha256sum -c -
mkdir "$w/fixture"; cp "$here/svg_fixture.cpp" "$w/fixture/"
cp "$QPA_LIB" "$w/fixture/libqdunit_related.a"; cp "$QPA_BRIDGE" "$w/fixture/libdunit_qpa_private.a"
cd "$w/fixture"
"$w/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit -D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_GUI_LIB -DQT_WIDGETS_LIB -DQT_SVG_LIB -DQT_SVGWIDGETS_LIB -DQT_NO_DEBUG -I"$b/include" -I"$b/include/QtGui" -I"$b/include/QtCore" -I"$b/include/QtWidgets" -I"$s/include" -I"$s/include/QtSvg" -I"$s/include/QtSvgWidgets" -I"$c/source/mkspecs/dunit-clang" -std=c++20 -O2 -Wall -Wextra -Werror -c svg_fixture.cpp -o svg_fixture.o
mapfile -t resource_rel < <(awk '{print $2}' "$here/../base-resources.sha256")
resources=(); for rel in "${resource_rel[@]}"; do resources+=("$b/$rel"); done
"$w/profile/dunit-runtime-cxx" svg_fixture.o "${resources[@]}" -Wl,--start-group libqdunit_related.a libdunit_qpa_private.a "$s/plugins/imageformats/libqsvg.a" "$s/lib/libQt6SvgWidgets.a" "$s/lib/libQt6Svg.a" "$b/lib/libQt6Widgets.a" "$b/lib/libQt6Gui.a" "$b/lib/libQt6Core.a" "$b/lib/libQt6BundledFreetype.a" "$b/lib/libQt6BundledHarfbuzz.a" "$b/lib/libQt6BundledLibpng.a" "$b/lib/libQt6BundledPcre2.a" "$b/lib/libQt6BundledZLIB.a" -Wl,--end-group -Wl,--no-undefined -o qt_svg_fixture
