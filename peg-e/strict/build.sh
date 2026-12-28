#!/bin/bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${CANDIDATE_DIR:?fresh strict GUI}" "${PEGE_SRC:?official source}" "${DUNIT_OS_ROOT:?strict source}" "${DUNIT_LLVM_BIN:?}" "${QPA_LIB:?}" "${QPA_BRIDGE:?}"
qwork=$(realpath "$CANDIDATE_DIR"); qbuild="$qwork/build"; cxx="$qwork/profile/dunit-runtime-cxx"; host="$qwork/host/host-prefix/libexec"; src=$(realpath "$PEGE_SRC"); os=$(realpath "$DUNIT_OS_ROOT")
printf '%s  %s\n' e38874e73b56feea6af6bf68445399480fec51a5db2774ed26a1a54a8b6a160b "$src" c296b898122c4931fcf1beba97b1e13d441892650fc6474780a74e4b4024bfad "$QPA_LIB" 72440cc9b7e23e23ac7d6e5d51ea56482b4f70d639ddf6cb1c00076b585b946a "$QPA_BRIDGE" | sha256sum -c -
(cd "$qbuild"; sha256sum -c "$here/base-artifacts.sha256")
port="$qbuild/peg-e-strict-native"
[ ! -e "$port" ]; mkdir -p "$port"/{obj,upstream}
qpa_plugin="$port/libqdunit_readback.a"; qpa_bridge="$port/libdunit_qpa_private.a"
cp "$QPA_LIB" "$qpa_plugin"; cp "$QPA_BRIDGE" "$qpa_bridge"
tar xzf "$src" --strip-components=1 -C "$port/upstream"
cp -a "$port/upstream"/{src,icons,COPYING,CREDITS} "$port/"
cp "$here/static-platform.cpp" "$port/static-platform.cpp"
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
    extra=(); [[ "$source" != "$port/src/main.cpp" ]] || extra+=(-Dmain=peg_e_main)
    "$cxx" "${flags[@]}" "${defs[@]}" "${inc[@]}" "${extra[@]}" -c "$source" -o "$port/obj/$(basename "$source" .cpp).o"
done
widgets_resources=("$qbuild"/src/widgets/CMakeFiles/Widgets_resources_*.dir/.qt/rcc/qrc_*init.cpp.o)
gui_resources=("$qbuild"/src/gui/CMakeFiles/Gui_resources_*.dir/.qt/rcc/qrc_*init.cpp.o)
[[ "${#widgets_resources[@]}" -eq 4 && "${#gui_resources[@]}" -eq 2 ]]
"$cxx" -o "$port/peg-e" "$port"/obj/*.o "${widgets_resources[@]}" "${gui_resources[@]}" -Wl,--start-group \
    "$qpa_plugin" "$qpa_bridge" \
    "$qbuild/lib/libQt6Widgets.a" "$qbuild/lib/libQt6Gui.a" "$qbuild/lib/libQt6Core.a" \
    "$qbuild/lib/libQt6BundledHarfbuzz.a" "$qbuild/lib/libQt6BundledFreetype.a" \
    "$qbuild/lib/libQt6BundledLibpng.a" "$qbuild/lib/libQt6BundledZLIB.a" "$qbuild/lib/libQt6BundledPcre2.a" -Wl,--end-group
python3 "$os/tools/check_userspace_elf.py" "$port/peg-e"
sha256sum "$port"/obj/*.o "$port/peg-e"
python3 - "$here/proofs/x86_64-native.json" "$port" <<'PYOUTPUT'
import hashlib,json,sys
from pathlib import Path
r=json.loads(Path(sys.argv[1]).read_text());p=Path(sys.argv[2])
for n,sha in r["object_hashes"].items():
 assert hashlib.sha256((p/"obj"/n).read_bytes()).hexdigest()==sha,n
assert hashlib.sha256((p/"peg-e").read_bytes()).hexdigest()==r["fixture_sha256"]
PYOUTPUT
mkdir -p "$port/overlay/app" "$port/overlay/assets/icons" "$port/overlay/system/share/dunit/apps/peg-e" \
    "$port/overlay/system/share/peg-e/icons" "$port/overlay/system/share/licenses/peg-e"
cp "$port/peg-e" "$port/overlay/app/"
cp "$here/dunit.toml" "$port/overlay/system/share/dunit/apps/peg-e/"
cp -a "$port/icons/oxygen/hicolor" "$port/overlay/system/share/peg-e/icons/"
cp "$port"/{COPYING,CREDITS} "$port/overlay/system/share/licenses/peg-e/"
cp "$port/icons/hicolor/64x64/apps/peg-e.png" "$port/overlay/assets/icons/peg-e.png"
printf '%s\n' "Native Peg-E strict candidate staged; not an installed package."
