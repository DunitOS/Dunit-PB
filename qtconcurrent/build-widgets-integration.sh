#!/bin/bash
# Continue the legitimate Concurrent-enabled candidate; do not touch old Qt.
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${CANDIDATE_DIR:?immutable previous qualified QtGuiCandidate}"
: "${CONCURRENT_WORK:?existing fresh Concurrent candidate}"
c=$(realpath "$CANDIDATE_DIR");w=$(realpath "$CONCURRENT_WORK")
[ "$w" != "$c" ]
grep -q '^#define QT_FEATURE_concurrent 1$' "$w/build/src/corelib/global/qconfig.h"
! grep -q '^#define QT_NO_CONCURRENT' "$w/build/src/corelib/global/qconfig.h"
mkdir -p "$w/build/src/gui/Gui_autogen/include" "$w/build/src/gui/.rcc" "$w/build/src/widgets/Widgets_autogen/include" "$w/build/src/widgets/.rcc"
ninja -C "$w/build" -j "${JOBS:-4}" Widgets Widgets_resources_1 Widgets_resources_2 Widgets_resources_3 Widgets_resources_4 Gui_resources_1 Gui_resources_2
(cd "$w/build" && sha256sum -c "$here/recipe/full-candidate.sha256")
while read -r hash file; do
    [ "$file" = lib/libQt6Concurrent.a ] || cmp "$c/build/$file" "$w/build/$file"
done < "$here/recipe/full-candidate.sha256"
for f in src/corelib/qtcore-config{,_p}.h src/gui/qtgui-config{,_p}.h src/widgets/qtwidgets-config{,_p}.h; do cmp "$c/build/$f" "$w/build/$f"; done
# Provide guarded byte-identical project-local mkspec and already approved host tools.
if [ ! -e "$w/mkspecs" ]; then cp -a "$c/source/mkspecs" "$w/mkspecs"; fi
diff -qr "$c/source/mkspecs/dunit-clang" "$w/mkspecs/dunit-clang"
if [ ! -e "$w/host/host-prefix" ]; then mkdir -p "$w/host"; cp -a "$c/host/host-prefix" "$w/host/"; fi
printf '%s\n' 'Combined native Qt candidate; individual app/runtime qualification remains required.'
