#!/usr/bin/env bash
# Genuine upstream Qt6 Notepad, native QtWidgets+PrintSupport+scoped-title QPA.
set -euo pipefail
: "${CANDIDATE_DIR:?qualified completed QtWidgets candidate}"
: "${DUNIT_OS_ROOT:?published native title compositor integration checkout}"
: "${DUNIT_LLVM_BIN:?exact qualified LLVM tools}"
: "${NOTEPAD_SRC:?official pinned Notepad source tar.gz}"
: "${PRINTSUPPORT_BUILD:?qualified separate PrintSupport module build directory}"
: "${QPA_TITLE_PLUGIN:?qualified native scoped-title plugin archive}"
: "${QPA_TITLE_BRIDGE:?qualified sealed native scoped-title bridge archive}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
qwork=$(realpath "$CANDIDATE_DIR"); qbuild="$qwork/build"
os=$(realpath "$DUNIT_OS_ROOT"); src=$(realpath "$NOTEPAD_SRC")
print=$(realpath "$PRINTSUPPORT_BUILD"); plugin=$(realpath "$QPA_TITLE_PLUGIN"); bridge=$(realpath "$QPA_TITLE_BRIDGE")
case "$print/" in "$qbuild/"*) ;; *) echo 'PrintSupport must reside inside the qualified Qt project build tree' >&2; exit 2;; esac
[ "$(git -C "$os" rev-parse HEAD)" = e67be02270214a561257acc76e6bdbd4564be46b ]
[ -z "$(git -C "$os" status --porcelain --untracked-files=no --ignore-submodules=all)" ]
python3 - "$here/proofs/link-inputs.json" "$src" "$qbuild" "$print" "$plugin" "$bridge" <<'PY'
import hashlib,json,sys
from pathlib import Path
pins=json.loads(Path(sys.argv[1]).read_text())
src,b,p,plugin,bridge=map(Path,sys.argv[2:])
def check(path,expected):
    if hashlib.sha256(path.read_bytes()).hexdigest()!=expected:
        raise SystemExit("unqualified native Qt input: "+str(path))
check(src,pins["source_archive_sha256"])
for name,digest in pins["qt_static_inputs"].items(): check(b/name,digest)
check(p/"lib/libQt6PrintSupport.a",pins["printsupport_library_sha256"])
check(p/"src/printsupport/qtprintsupport-config.h",pins["printsupport_config_sha256"])
check(plugin,pins["qpa_plugin_sha256"])
check(bridge,pins["qpa_bridge_sha256"])
PY
name=${NOTEPAD_BUILD_NAME:-notepad-native-candidate}
[[ "$name" =~ ^notepad-[a-zA-Z0-9_-]+$ ]]
port="$qbuild/$name"; [ ! -e "$port" ] || { echo 'candidate exists; use fresh name' >&2; exit 1; }
mkdir -p "$port"/{source,obj}
tar -xzf "$src" --strip-components=1 -C "$port/source"
install -m644 "$plugin" "$port/libqdunit_title.a"
install -m644 "$bridge" "$port/libdunit_qpa_title_private.a"
python3 - "$here/proofs/link-inputs.json" "$port" <<'PY'
import hashlib,json,sys
from pathlib import Path
pins=json.loads(Path(sys.argv[1]).read_text());p=Path(sys.argv[2])
for name,key in (("libqdunit_title.a","qpa_plugin_sha256"),("libdunit_qpa_title_private.a","qpa_bridge_sha256")):
    if hashlib.sha256((p/name).read_bytes()).hexdigest()!=pins[key]:raise SystemExit("staged QPA archive changed")
PY
printf '#include <QtPlugin>\nQ_IMPORT_PLUGIN(QDunitIntegrationPlugin)\n' > "$port/static-platform.cpp"
# Exported headers of the separately qualified module come before placeholder
# headers of unbuilt base-tree PrintSupport. Preserve actual feature config.
inc=(-I"$print/include" -I"$print/include/QtPrintSupport" -I"$qbuild/include" -I"$qbuild/include/QtCore" -I"$qbuild/include/QtGui" -I"$qbuild/include/QtWidgets" -I"$port/source/src" -I"$port/obj")
defs=(-D__dunit__=1 -D_GNU_SOURCE=1 -DQT_STATIC -DQT_CORE_LIB -DQT_GUI_LIB -DQT_WIDGETS_LIB -DQT_PRINTSUPPORT_LIB -DQT_NO_DEBUG)
flags=(-std=c++20 -O2 -fPIC -DNDEBUG -ffunction-sections -fdata-sections)
host="$qwork/host/host-prefix/libexec"; cxx="$qwork/profile/dunit-runtime-cxx"
export DUNIT_LLVM_BIN
"$host/uic" --version
"$host/moc" --version
"$host/rcc" --version
"$host/uic" "$port/source/src/notepad.ui" -o "$port/obj/ui_notepad.h"
"$host/moc" "${defs[@]}" "${inc[@]}" "$port/source/src/notepad.h" -o "$port/obj/moc_notepad.cpp"
SOURCE_DATE_EPOCH=1783249821 "$host/rcc" --name notepad "$port/source/src/notepad.qrc" -o "$port/obj/qrc_notepad.cpp"
for source in "$port/source/src/main.cpp" "$port/source/src/notepad.cpp" "$port/obj/moc_notepad.cpp" "$port/obj/qrc_notepad.cpp" "$port/static-platform.cpp"; do
 "$cxx" "${flags[@]}" "${defs[@]}" "${inc[@]}" -c "$source" -o "$port/obj/$(basename "$source" .cpp).o"
done
widgets_resources=("$qbuild"/src/widgets/CMakeFiles/Widgets_resources_*.dir/.qt/rcc/qrc_*init.cpp.o)
gui_resources=("$qbuild"/src/gui/CMakeFiles/Gui_resources_*.dir/.qt/rcc/qrc_*init.cpp.o)
[[ "${#widgets_resources[@]}" -eq 4 && "${#gui_resources[@]}" -eq 2 ]]
"$cxx" -o "$port/notepad" "$port/obj/"*.o "${widgets_resources[@]}" "${gui_resources[@]}" -Wl,--start-group \
 "$port/libqdunit_title.a" "$port/libdunit_qpa_title_private.a" "$print/lib/libQt6PrintSupport.a" \
 "$qbuild/lib/libQt6Widgets.a" "$qbuild/lib/libQt6Gui.a" "$qbuild/lib/libQt6Core.a" \
 "$qbuild/lib/libQt6BundledHarfbuzz.a" "$qbuild/lib/libQt6BundledFreetype.a" "$qbuild/lib/libQt6BundledLibpng.a" \
 "$qbuild/lib/libQt6BundledZLIB.a" "$qbuild/lib/libQt6BundledPcre2.a" -Wl,--end-group -Wl,--no-undefined
python3 "$os/tools/check_userspace_elf.py" "$port/notepad"
sha256sum "$port/notepad" "$port/obj/"*.o
python3 - "$here/proofs/link-inputs.json" "$port" <<'PY'
import hashlib,json,sys
from pathlib import Path
pins=json.loads(Path(sys.argv[1]).read_text());p=Path(sys.argv[2])
def check(f,h):
    if hashlib.sha256(f.read_bytes()).hexdigest()!=h:raise SystemExit("native Notepad output differs: "+str(f))
for name,h in pins["application_objects"].items():check(p/"obj"/name,h)
check(p/"notepad",pins["app_sha256"])
PY
mkdir -p "$port/overlay/app" "$port/overlay/assets/icons" "$port/overlay/system/share/dunit/apps/notepad" "$port/overlay/system/share/licenses/notepad"
cp "$port/notepad" "$port/overlay/app/"
cp "$here/dunit.toml" "$port/overlay/system/share/dunit/apps/notepad/"
cp "$port/source/src/images/app_icon.png" "$port/overlay/assets/icons/notepad.png"
cp "$port/source/LICENSE" "$port/overlay/system/share/licenses/notepad/"
printf '%s\n' 'Exact native Notepad read/edit candidate staged; not an installed package.'
