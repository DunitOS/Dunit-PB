#!/usr/bin/env bash
# Real upstream XaoS native CPU raster + stable identity/modal QPA; no installation.
set -euo pipefail
: "${CANDIDATE_DIR:?built QtWidgets/Dunit QPA candidate}"
: "${XAOS_SRC:?pinned upstream Git checkout}"
: "${DUNIT_OS_ROOT:?pinned SDK checkout}"
: "${DUNIT_LLVM_BIN:?exact qualified LLVM bin}"
: "${XAOS_LRELEASE:?verified Qt 5.15.15 host-only lrelease}"
: "${XAOS_MODAL_QPA:?exact stable-identity modal platform archive}"
: "${XAOS_MODAL_BRIDGE:?exact sealed modal bridge archive}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
qwork=$(realpath "$CANDIDATE_DIR")
qbuild="$qwork/build"
cxx="$qwork/profile/dunit-runtime-cxx"
cc="$qwork/profile/dunit-runtime-cc"
host="$qwork/host/host-prefix/libexec"
src_git=$(realpath "$XAOS_SRC")
os=$(realpath "$DUNIT_OS_ROOT")
lrelease=$(realpath "$XAOS_LRELEASE")
platform=$(realpath "$XAOS_MODAL_QPA")
bridge=$(realpath "$XAOS_MODAL_BRIDGE")
revision=85318a73f076443e234e5e41a8354b4441150c61
[[ "$(git -C "$src_git" rev-parse HEAD)" == "$revision" ]]
[[ "$(git -C "$src_git" rev-parse 'HEAD^{tree}')" == 5aa8dfdfacfe85ff0e092fd739e4bf8958c83a28 ]]
[[ "$(git -C "$os" rev-parse HEAD)" == 9d918085ec4a407ab48611904bf700f1ffd8c858 ]]
printf '%s  %s\n' \
   8a3048a6461d148ea29b4d32fcde18ac00017a7bb0c8c873e040ff7134f6eee7 "$platform" \
   755afe71e8f212dcf8a8a119dd70cd81d21df63e5f6b8aaa64a81b3d3ac8a92d "$bridge" \
   a62b4433aea1a38ebecbc689960b5cae231f49684fe97d3c212e2c99e11b06f0 "$host/moc" \
   983dfd3195a0fd7c716903c6ec0b288285232ad71b2a0e997b90f85dbde2e22c "$host/rcc" \
   05936f8b7d5b30cb9eada4596c4d9d88585521a5c1b6b541967cee8376800453 "$lrelease" \
   dc1cf194241111b33801040bd723b820c99980b1f26d05ac0ccbc6165a9dc988 "$here/patches/dunit-status-title.patch" \
   ace85c36225e35a7a65e6ea780d9e478213cddaecd8895214a3471e6f3d4835b "$here/patches/fix-display-context-lifetime.patch" | sha256sum -c -
python3 - "$here/proofs/modal-canonical-link-inputs.json" "$qbuild" <<'PY'
import hashlib,json,sys
from pathlib import Path
receipt=json.loads(Path(sys.argv[1]).read_text())
root=Path(sys.argv[2])
for name,expected in receipt.items():
    if hashlib.sha256((root/name).read_bytes()).hexdigest()!=expected:
        raise SystemExit("unqualified Qt static link input: "+name)
PY
name=${XAOS_BUILD_NAME:-xaos-modal-candidate}
[[ "$name" =~ ^xaos-[a-zA-Z0-9_-]+$ ]]
port="$qbuild/$name"
[ ! -e "$port" ] || { echo "candidate already exists" >&2; exit 1; }
mkdir -p "$port"/{obj,upstream}
# The SDK wrapper also confines native link inputs to this build tree.
cp -- "$platform" "$port/libqdunit_modal-identity.a"
cp -- "$bridge" "$port/libdunit_qpa_private.a"
printf '%s  %s\n' \
   8a3048a6461d148ea29b4d32fcde18ac00017a7bb0c8c873e040ff7134f6eee7 "$port/libqdunit_modal-identity.a" \
   755afe71e8f212dcf8a8a119dd70cd81d21df63e5f6b8aaa64a81b3d3ac8a92d "$port/libdunit_qpa_private.a" | sha256sum -c -
git -C "$src_git" archive --format=tar "$revision" > "$port/upstream.tar"
printf '%s  %s\n' 235b01de127ea293a5f8e4609715b9a9499b6cd6ea7be1347a1ee684568a46ea "$port/upstream.tar" | sha256sum -c -
tar xf "$port/upstream.tar" -C "$port/upstream"
src="$port/upstream"
patch -p1 -d "$src" < "$here/patches/fix-display-context-lifetime.patch"
patch -p1 -d "$src" < "$here/patches/dunit-status-title.patch"
printf '#include <QtPlugin>\nQ_IMPORT_PLUGIN(QDunitIntegrationPlugin)\n' > "$port/static-platform.cpp"
cd "$qbuild"
export DUNIT_LLVM_BIN
export SOURCE_DATE_EPOCH=1705561552
"$host/moc" --version
"$host/rcc" --version
"$lrelease" -version
inc=(-I"$qbuild/include" -I"$qbuild/include/QtCore" -I"$qbuild/include/QtGui" -I"$qbuild/include/QtWidgets" -I"$src/src/include" -I"$src/src/ui")
defs=(-D__dunit__=1 -D_GNU_SOURCE=1 -D_LARGEFILE64_SOURCE -D_LARGEFILE_SOURCE -DQT_NO_DEBUG -DQT_STATIC -DQT_CORE_LIB -DQT_GUI_LIB -DQT_WIDGETS_LIB -DUSE_LONG_DOUBLE -DUSE_SFFE -DSFFE_CMPLX_GSL '-DDATAPATH="/system/share/XaoS"')
flags=(-std=c++20 -O2 -fPIC -DNDEBUG -ffunction-sections -fdata-sections)
for n in customdialog fractalwidget mainwindow; do
    "$host/moc" "${defs[@]}" "${inc[@]}" "$src/src/ui/$n.h" -o "$port/obj/moc_$n.cpp"
done
for ts in "$src"/i18n/*.ts; do
    "$lrelease" "$ts" >/dev/null
done
"$host/rcc" --name XaoS "$src/XaoS.qrc" -o "$port/obj/qrc_XaoS.cpp"
python3 - "$src" > "$port/sources.txt" <<'PY'
from pathlib import Path
import sys,re
p=Path(sys.argv[1])
sources=[]
for pri in sorted(p.glob('src/*/*.pri')):
    for name in re.findall(r'\$\$PWD/([^\s]+\.(?:cpp|c))\b',pri.read_text(encoding='utf-8-sig')):
        sources.append(pri.parent/name)
assert len(sources)==47
assert len({s.stem for s in sources})==47
for source in sources:
    assert source.is_file()
    print(source)
PY
cat >> "$port/sources.txt" <<END
$port/obj/moc_customdialog.cpp
$port/obj/moc_fractalwidget.cpp
$port/obj/moc_mainwindow.cpp
$port/obj/qrc_XaoS.cpp
$port/static-platform.cpp
END
mapfile -t sources < "$port/sources.txt"
compile() {
    local source="$1"
    if [[ "$source" == *.c ]]; then
        "$cc" -std=c17 -O2 -fPIC "${defs[@]}" "${inc[@]}" -c "$source" -o "$port/obj/$(basename "$source" .c).o"
    else
        "$cxx" "${flags[@]}" "${defs[@]}" "${inc[@]}" -c "$source" -o "$port/obj/$(basename "$source" .cpp).o"
    fi
}
jobs=${XAOS_BUILD_JOBS:-1}
[[ "$jobs" =~ ^[1-4]$ ]]
pids=()
for source in "${sources[@]}"; do
    compile "$source" &
    pids+=("$!")
    if (( ${#pids[@]} >= jobs )); then
        for pid in "${pids[@]}"; do wait "$pid"; done
        pids=()
    fi
done
for pid in "${pids[@]}"; do wait "$pid"; done
# All 52 app objects are identical to the already qualified legacy build;
# only the native platform and sealed bridge are different link inputs.
python3 - "$here/proofs/x86_64-native.json" "$port/obj" <<'PYOBJ'
import hashlib,json,sys
from pathlib import Path
expected=json.loads(Path(sys.argv[1]).read_text())["object_hashes"]
actual={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in Path(sys.argv[2]).glob("*.o")}
if actual!=expected:
    raise SystemExit("unqualified XaoS object set")
PYOBJ
widgets_resources=("$qbuild"/src/widgets/CMakeFiles/Widgets_resources_*.dir/.qt/rcc/qrc_*init.cpp.o)
gui_resources=("$qbuild"/src/gui/CMakeFiles/Gui_resources_*.dir/.qt/rcc/qrc_*init.cpp.o)
[[ "${#widgets_resources[@]}" -eq 4 && "${#gui_resources[@]}" -eq 2 ]]
"$cxx" -o "$port/xaos" "$port"/obj/*.o "${widgets_resources[@]}" "${gui_resources[@]}" -Wl,--start-group \
    "$port/libqdunit_modal-identity.a" "$port/libdunit_qpa_private.a" \
    "$qbuild/lib/libQt6Widgets.a" "$qbuild/lib/libQt6Gui.a" "$qbuild/lib/libQt6Core.a" \
    "$qbuild/lib/libQt6BundledHarfbuzz.a" "$qbuild/lib/libQt6BundledFreetype.a" "$qbuild/lib/libQt6BundledLibpng.a" "$qbuild/lib/libQt6BundledZLIB.a" "$qbuild/lib/libQt6BundledPcre2.a" -Wl,--end-group
python3 "$os/tools/check_userspace_elf.py" "$port/xaos"
printf '%s  %s\n' d3b1d427b37b674d79ac6545e35366bbc6b23ea331bfd8a898a12d48a8bc37b6 "$port/xaos" | sha256sum -c -
sha256sum "$port"/obj/*.o "$port/xaos"
mkdir -p "$port/overlay/app" "$port/overlay/assets/icons" "$port/overlay/system/share/dunit/apps/xaos" \
    "$port/overlay/system/share/XaoS" "$port/overlay/system/share/licenses/xaos"
cp "$port/xaos" "$port/overlay/app/"
cp "$here/dunit.toml" "$port/overlay/system/share/dunit/apps/xaos/"
cp -a "$src"/{catalogs,examples,tutorial} "$port/overlay/system/share/XaoS/"
cp "$src"/{COPYING,CREDITS.md} "$port/overlay/system/share/licenses/xaos/"
cp "$src/xdg/xaos.png" "$port/overlay/assets/icons/xaos.png"
printf '%s\n' 'Native modal candidate staged; not an installed package.'
