#!/usr/bin/env bash
# Relink only the scoped QPA on exact canonical unmodified upstream Notepad objects.
set -euo pipefail
: "${CANDIDATE_DIR:?qualified QtWidgets candidate}"
: "${NOTEPAD_OBJECT_DIR:?canonical Notepad object directory}"
: "${PRINTSUPPORT_BUILD:?qualified QtPrintSupport module build}"
: "${QPA_CLIP_PLUGIN:?exact scoped clipboard QPA archive}"
: "${QPA_CLIP_BRIDGE:?exact scoped clipboard bridge archive}"
: "${DUNIT_OS_ROOT:?published native clipboard integration checkout}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
NOTEPAD_LINK_PINS="$here/../proofs/link-inputs.json"
[ "$(sha256sum "$NOTEPAD_LINK_PINS" | cut -d' ' -f1)" = 9b4abe9c3b71772fd3f3104f560f2ab50f94ade4ed367aff529e0de0ab9f50f9 ]
: "${NOTEPAD_CLIP_WORK:?new output directory}"
work=$(realpath "$CANDIDATE_DIR"); obj=$(realpath "$NOTEPAD_OBJECT_DIR"); print=$(realpath "$PRINTSUPPORT_BUILD"); out=$(realpath -m "$NOTEPAD_CLIP_WORK")
[ ! -e "$out" ]
[ "$(git -C "$DUNIT_OS_ROOT" rev-parse HEAD)" = d570521eab28c8109678738f56878054e30bb439 ]
python3 - "$NOTEPAD_LINK_PINS" "$work/build" "$obj" "$print" <<'PY'
import sys,json,hashlib
from pathlib import Path
pins=json.loads(Path(sys.argv[1]).read_text());build,obj,ps=map(Path,sys.argv[2:])
for base,paths in ((build,pins["qt_static_inputs"]),(obj,pins["application_objects"])):
    for name,digest in paths.items():
        p=base/name
        if hashlib.sha256(p.read_bytes()).hexdigest()!=digest:raise SystemExit("canonical input mismatch: "+str(p))
if hashlib.sha256((ps/"lib/libQt6PrintSupport.a").read_bytes()).hexdigest()!=pins["printsupport_library_sha256"]:raise SystemExit("PrintSupport mismatch")
if set(p.name for p in obj.glob("*.o"))!=set(pins["application_objects"]):raise SystemExit("unexpected extra application objects")
PY
[ "$(sha256sum "$QPA_CLIP_PLUGIN" | cut -d' ' -f1)" = f30ee633d37cf963ff4862999b7b666ae32988ed7af235fce3698e238d3a9f0b ]
[ "$(sha256sum "$QPA_CLIP_BRIDGE" | cut -d' ' -f1)" = 72440cc9b7e23e23ac7d6e5d51ea56482b4f70d639ddf6cb1c00076b585b946a ]
mkdir "$out"
widgets_resources=("$work/build"/src/widgets/CMakeFiles/Widgets_resources_*.dir/.qt/rcc/qrc_*init.cpp.o)
gui_resources=("$work/build"/src/gui/CMakeFiles/Gui_resources_*.dir/.qt/rcc/qrc_*init.cpp.o)
[[ "${#widgets_resources[@]}" -eq 4 && "${#gui_resources[@]}" -eq 2 ]]
"$work/profile/dunit-runtime-cxx" -o "$out/notepad" "$obj/"*.o "${widgets_resources[@]}" "${gui_resources[@]}" -Wl,--start-group \
 "$QPA_CLIP_PLUGIN" "$QPA_CLIP_BRIDGE" "$print/lib/libQt6PrintSupport.a" \
 "$work/build/lib/libQt6Widgets.a" "$work/build/lib/libQt6Gui.a" "$work/build/lib/libQt6Core.a" \
 "$work/build/lib/libQt6BundledHarfbuzz.a" "$work/build/lib/libQt6BundledFreetype.a" "$work/build/lib/libQt6BundledLibpng.a" \
 "$work/build/lib/libQt6BundledZLIB.a" "$work/build/lib/libQt6BundledPcre2.a" -Wl,--end-group -Wl,--no-undefined
python3 "$DUNIT_OS_ROOT/tools/check_userspace_elf.py" "$out/notepad"
(cd "$out"; sha256sum -c <<'PIN'
9871374ebdf0a4b52d846a9e2a6614b9b02e90ac37a83167f132dc53e0528af1  notepad
PIN
)
