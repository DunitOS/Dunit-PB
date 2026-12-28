#!/bin/bash
set -euo pipefail
: "${CANDIDATE_DIR:?fresh strict process+concurrent candidate after Core build}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd); w=$(realpath "$CANDIDATE_DIR")
(cd "$w/build"; sha256sum -c "$here/../proofs/core-artifacts.sha256")
grep -Fxq '#define QT_FEATURE_process 1' "$w/build/src/corelib/qtcore-config.h"
grep -Fxq '#define QT_FEATURE_concurrent 1' "$w/build/src/corelib/global/qconfig.h"
mkdir -p "$w/build/src/gui/Gui_autogen/include" "$w/build/src/gui/.rcc" "$w/build/src/widgets/Widgets_autogen/include" "$w/build/src/widgets/.rcc"
ninja -C "$w/build" -j "${JOBS:-5}" Widgets Widgets_resources_1 Widgets_resources_2 Widgets_resources_3 Widgets_resources_4 Gui_resources_1 Gui_resources_2
(cd "$w/build"; sha256sum -c "$here/full-candidate.sha256"; sha256sum -c "$here/proofs/generated-config.sha256")
if [ -e "$w/artifacts.sha256" ]; then cmp "$here/full-candidate.sha256" "$w/artifacts.sha256"; else cp "$here/full-candidate.sha256" "$w/artifacts.sha256"; fi
