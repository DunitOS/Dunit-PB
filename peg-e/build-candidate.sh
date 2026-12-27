#!/usr/bin/env bash
# Real upstream Peg-E, ordinary native Dunit QtWidgets single-window candidate.
set -euo pipefail
: "${CANDIDATE_DIR:?built QtWidgets/Dunit QPA candidate}"
: "${PEGE_SRC:?pinned upstream Peg-E archive}"
: "${DUNIT_OS_ROOT:?DunitOS SDK checkout}"
: "${DUNIT_LLVM_BIN:?exact qualified LLVM bin}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
qwork=$(realpath "$CANDIDATE_DIR")
qbuild="$qwork/build"
cxx="$qwork/profile/dunit-runtime-cxx"
host="$qwork/host/host-prefix/libexec"
src=$(realpath "$PEGE_SRC")
os=$(realpath "$DUNIT_OS_ROOT")
printf '%s  %s\n' e38874e73b56feea6af6bf68445399480fec51a5db2774ed26a1a54a8b6a160b "$src" | sha256sum -c -
[ "$(git -C "$os" rev-parse HEAD)" = b6dc60e45cde0da3fe4bfb00864a19410a33bb77 ] || {
 echo 'This Peg-E candidate expects the exact qualified DunitOS SDK source' >&2; exit 1;
}
python3 - "$here/proofs/canonical-link-inputs.json" "$qbuild" <<'PY'
import hashlib,json,sys
from pathlib import Path
receipt=json.loads(Path(sys.argv[1]).read_text())
root=Path(sys.argv[2])
for name,expected in receipt.items():
    if hashlib.sha256((root/name).read_bytes()).hexdigest()!=expected:
        raise SystemExit("unqualified Qt static link input: "+name)
PY
# Every input is under the SDK project root. Independent fresh directories
# are permitted but only one exact name, never a path or external location.
name=${PEGE_BUILD_NAME:-peg-e-candidate}
[[ "$name" =~ ^peg-e-[a-zA-Z0-9_-]+$ ]]
port="$qbuild/$name"
[ ! -e "$port" ] || { echo "candidate already exists" >&2; exit 1; }
mkdir -p "$port"/{obj,upstream}
tar xzf "$src" --strip-components=1 -C "$port/upstream"
cp -a "$port/upstream"/{src,icons,COPYING,CREDITS} "$port/"
printf '#include <QtPlugin>\nQ_IMPORT_PLUGIN(QDunitIntegrationPlugin)\n' > "$port/static-platform.cpp"
cd "$qbuild"
export DUNIT_LLVM_BIN
inc=(-I"$qbuild/include" -I"$qbuild/include/QtCore" -I"$qbuild/include/QtGui" -I"$qbuild/include/QtWidgets" -I"$port/src")
defs=(-D__dunit__=1 -D_GNU_SOURCE=1 -D_LARGEFILE64_SOURCE -D_LARGEFILE_SOURCE -DQT_NO_DEBUG -DQT_STATIC -DQT_CORE_LIB -DQT_GUI_LIB -DQT_WIDGETS_LIB -DQT_NO_KEYWORDS '-DVERSIONSTR="1.3.7"' '-DPEGE_DATADIR="../system/share/peg-e"')
flags=(-std=c++17 -O2 -fPIC -DNDEBUG -ffunction-sections -fdata-sections)
"$host/moc" --version
"$host/rcc" --version
for n in board locale_dialog window; do
    "$host/moc" "${defs[@]}" "${inc[@]}" "$port/src/$n.h" -o "$port/obj/moc_$n.cpp"
done
SOURCE_DATE_EPOCH=1784812256 "$host/rcc" --name icon "$port/icons/icon.qrc" -o "$port/obj/qrc_icon.cpp"
for source in "$port"/src/*.cpp "$port"/obj/moc_*.cpp "$port/obj/qrc_icon.cpp" "$port/static-platform.cpp"; do
    "$cxx" "${flags[@]}" "${defs[@]}" "${inc[@]}" -c "$source" -o "$port/obj/$(basename "$source" .cpp).o"
done
widgets_resources=("$qbuild"/src/widgets/CMakeFiles/Widgets_resources_*.dir/.qt/rcc/qrc_*init.cpp.o)
gui_resources=("$qbuild"/src/gui/CMakeFiles/Gui_resources_*.dir/.qt/rcc/qrc_*init.cpp.o)
[[ "${#widgets_resources[@]}" -eq 4 && "${#gui_resources[@]}" -eq 2 ]]
"$cxx" -o "$port/peg-e" "$port"/obj/*.o "${widgets_resources[@]}" "${gui_resources[@]}" -Wl,--start-group \
    "$qbuild/plugins/platforms/libqdunit.a" "$qbuild/lib/libdunit_qpa_private.a" \
    "$qbuild/lib/libQt6Widgets.a" "$qbuild/lib/libQt6Gui.a" "$qbuild/lib/libQt6Core.a" \
    "$qbuild/lib/libQt6BundledHarfbuzz.a" "$qbuild/lib/libQt6BundledFreetype.a" \
    "$qbuild/lib/libQt6BundledLibpng.a" "$qbuild/lib/libQt6BundledZLIB.a" "$qbuild/lib/libQt6BundledPcre2.a" -Wl,--end-group
python3 "$os/tools/check_userspace_elf.py" "$port/peg-e"
sha256sum "$port"/obj/*.o "$port/peg-e"
mkdir -p "$port/overlay/app" "$port/overlay/assets/icons" "$port/overlay/system/share/dunit/apps/peg-e" \
    "$port/overlay/system/share/peg-e/icons" "$port/overlay/system/share/licenses/peg-e"
cp "$port/peg-e" "$port/overlay/app/"
cp "$here/dunit.toml" "$port/overlay/system/share/dunit/apps/peg-e/"
cp -a "$port/icons/oxygen/hicolor" "$port/overlay/system/share/peg-e/icons/"
cp "$port"/{COPYING,CREDITS} "$port/overlay/system/share/licenses/peg-e/"
cp "$port/icons/hicolor/64x64/apps/peg-e.png" "$port/overlay/assets/icons/peg-e.png"
printf '%s\n' 'Native single-window candidate staged; not an installed package.'
