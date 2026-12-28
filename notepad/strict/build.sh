#!/bin/bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${CANDIDATE_DIR:?fresh strict GUI}" "${NOTEPAD_SRC:?official source}" "${DUNIT_OS_ROOT:?strict source}" "${DUNIT_LLVM_BIN:?}" "${QPA_LIB:?}" "${QPA_BRIDGE:?}" "${PRINTSUPPORT_BUILD:?fresh strict PrintSupport}"
qwork=$(realpath "$CANDIDATE_DIR"); qbuild="$qwork/build"; os=$(realpath "$DUNIT_OS_ROOT"); src=$(realpath "$NOTEPAD_SRC"); print=$(realpath "$PRINTSUPPORT_BUILD"); plugin=$(realpath "$QPA_LIB"); bridge=$(realpath "$QPA_BRIDGE")
case "$print/" in "$qbuild/"*) ;; *) exit 2;; esac
printf '%s  %s\n' 80ed1ebbc71cbbc8ecd142cba58a8ce4585acd7375c0e83a02295102e06e9493 "$src" c296b898122c4931fcf1beba97b1e13d441892650fc6474780a74e4b4024bfad "$plugin" 72440cc9b7e23e23ac7d6e5d51ea56482b4f70d639ddf6cb1c00076b585b946a "$bridge" 0b1b65c491ae0dcab599ebd30fa17c1705e31fe1ec71a65267e3f31fa2c015e7 "$print/lib/libQt6PrintSupport.a" | sha256sum -c -
(cd "$qbuild"; sha256sum -c "$here/base-artifacts.sha256")
name=${NOTEPAD_BUILD_NAME:-notepad-native-candidate}
[[ "$name" =~ ^notepad-[a-zA-Z0-9_-]+$ ]]
port="$qbuild/$name"; [ ! -e "$port" ] || { echo 'candidate exists; use fresh name' >&2; exit 1; }
mkdir -p "$port"/{source,obj}
tar -xzf "$src" --strip-components=1 -C "$port/source"
install -m644 "$plugin" "$port/libqdunit_title.a"
install -m644 "$bridge" "$port/libdunit_qpa_title_private.a"
cp "$here/static-platform.cpp" "$port/static-platform.cpp"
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
 extra=(); [[ "$source" != "$port/source/src/main.cpp" ]] || extra+=(-Dmain=notepad_main)
 "$cxx" "${flags[@]}" "${defs[@]}" "${inc[@]}" "${extra[@]}" -c "$source" -o "$port/obj/$(basename "$source" .cpp).o"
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
python3 - "$here/proofs/x86_64-native.json" "$port" <<'PYOUTPUT'
import hashlib,json,sys
from pathlib import Path
r=json.loads(Path(sys.argv[1]).read_text());p=Path(sys.argv[2])
for n,sha in r["object_hashes"].items():
 assert hashlib.sha256((p/"obj"/n).read_bytes()).hexdigest()==sha,n
assert hashlib.sha256((p/"notepad").read_bytes()).hexdigest()==r["fixture_sha256"]
PYOUTPUT
mkdir -p "$port/overlay/app" "$port/overlay/assets/icons" "$port/overlay/system/share/dunit/apps/notepad" "$port/overlay/system/share/licenses/notepad"
cp "$port/notepad" "$port/overlay/app/"
cp "$here/dunit.toml" "$port/overlay/system/share/dunit/apps/notepad/"
cp "$port/source/src/images/app_icon.png" "$port/overlay/assets/icons/notepad.png"
cp "$port/source/LICENSE" "$port/overlay/system/share/licenses/notepad/"
printf '%s\n' 'Native strict Notepad candidate staged; not an installed package.'
