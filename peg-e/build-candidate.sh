#!/usr/bin/env bash
# Real upstream Peg-E, qualified legacy and opt-in native Qt QPA profiles.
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
profile=${PEGE_QPA_PROFILE:-legacy}
case "$profile" in
 legacy)
    expected_sdk=b6dc60e45cde0da3fe4bfb00864a19410a33bb77
    qpa_plugin="$qbuild/plugins/platforms/libqdunit.a"
    qpa_bridge="$qbuild/lib/libdunit_qpa_private.a"
    ;;
 multi|modal)
    : "${PEGE_QPA_PLUGIN:?exact isolated Qt QPA candidate archive}"
    : "${PEGE_QPA_BRIDGE:?exact isolated sealed Rust bridge archive}"
    qpa_plugin=$(realpath "$PEGE_QPA_PLUGIN")
    qpa_bridge=$(realpath "$PEGE_QPA_BRIDGE")
    expected_sdk=$(python3 - "$here/proofs/opt-in-link-inputs.json" "$profile" <<'PYPROFILE'
import json,sys
from pathlib import Path
print(json.loads(Path(sys.argv[1]).read_text())["profiles"][sys.argv[2]]["sdk_revision"])
PYPROFILE
)
    [ -z "$(git -C "$os" status --porcelain --untracked-files=no --ignore-submodules=all)" ] || {
     echo 'Opt-in candidates require a clean pinned SDK checkout' >&2; exit 1;
    }
    ;;
 *) echo "Unknown Peg-E QPA profile: $profile" >&2; exit 2 ;;
esac
[ "$(git -C "$os" rev-parse HEAD)" = "$expected_sdk" ] || {
 echo 'This Peg-E candidate expects the exact qualified DunitOS SDK source' >&2; exit 1;
}
python3 - "$here/proofs" "$qbuild" "$profile" "$qpa_plugin" "$qpa_bridge" <<'PYCHECK'
import hashlib,json,sys
from pathlib import Path
proofs,root=map(Path,sys.argv[1:3])
profile,plugin,bridge=sys.argv[3:]
def check(path,expected):
    if hashlib.sha256(path.read_bytes()).hexdigest()!=expected:
        raise SystemExit("unqualified Qt static link input: "+str(path))
if profile=="legacy":
    receipt=json.loads((proofs/"canonical-link-inputs.json").read_text())
else:
    pins=json.loads((proofs/"opt-in-link-inputs.json").read_text())
    receipt=pins["qt_static_inputs"]
    choice=pins["profiles"][profile]
    check(Path(plugin),choice["qpa_plugin_sha256"])
    check(Path(bridge),choice["qpa_bridge_sha256"])
for name,expected in receipt.items():
    check(root/name,expected)
PYCHECK
# Every input is under the SDK project root. Independent fresh directories
# are permitted but only one exact name, never a path or external location.
default_name=peg-e-candidate
[ "$profile" = legacy ] || default_name="peg-e-$profile-candidate"
name=${PEGE_BUILD_NAME:-$default_name}
[[ "$name" =~ ^peg-e-[a-zA-Z0-9_-]+$ ]]
port="$qbuild/$name"
[ ! -e "$port" ] || { echo "candidate already exists" >&2; exit 1; }
mkdir -p "$port"/{obj,upstream}
if [ "$profile" != legacy ]; then
    # The qualified C++ project wrapper accepts only inputs inside its build
    # boundary. Stage the already-pinned external candidate archives there,
    # then re-verify the staged bytes before any link.
    install -m644 "$qpa_plugin" "$port/libqdunit_opt_in.a"
    install -m644 "$qpa_bridge" "$port/libdunit_qpa_opt_in.a"
    qpa_plugin="$port/libqdunit_opt_in.a"
    qpa_bridge="$port/libdunit_qpa_opt_in.a"
    python3 - "$here/proofs/opt-in-link-inputs.json" "$profile" "$qpa_plugin" "$qpa_bridge" <<'PYLOCAL'
import hashlib,json,sys
from pathlib import Path
r=json.loads(Path(sys.argv[1]).read_text())["profiles"][sys.argv[2]]
for argument,key in ((sys.argv[3],"qpa_plugin_sha256"),(sys.argv[4],"qpa_bridge_sha256")):
    if hashlib.sha256(Path(argument).read_bytes()).hexdigest()!=r[key]:
        raise SystemExit("staged QPA candidate archive differs")
PYLOCAL
fi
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
    "$qpa_plugin" "$qpa_bridge" \
    "$qbuild/lib/libQt6Widgets.a" "$qbuild/lib/libQt6Gui.a" "$qbuild/lib/libQt6Core.a" \
    "$qbuild/lib/libQt6BundledHarfbuzz.a" "$qbuild/lib/libQt6BundledFreetype.a" \
    "$qbuild/lib/libQt6BundledLibpng.a" "$qbuild/lib/libQt6BundledZLIB.a" "$qbuild/lib/libQt6BundledPcre2.a" -Wl,--end-group
python3 "$os/tools/check_userspace_elf.py" "$port/peg-e"
sha256sum "$port"/obj/*.o "$port/peg-e"
# A different link input, compiler output, or unexpected resource must not be
# labeled as this exact opt-in candidate. The historical default stays intact.
if [ "$profile" != legacy ]; then
 python3 - "$here/proofs" "$profile" "$port" <<'PYOUTPUT'
import hashlib,json,sys
from pathlib import Path
proofs=Path(sys.argv[1]);profile=sys.argv[2];port=Path(sys.argv[3])
def check(path,expected):
    if hashlib.sha256(path.read_bytes()).hexdigest()!=expected:
        raise SystemExit("Peg-E output differs from qualified candidate: "+str(path))
canonical=json.loads((proofs/"x86_64-canonical.json").read_text())
pins=json.loads((proofs/"opt-in-link-inputs.json").read_text())["profiles"][profile]
for filename,expected in canonical["object_hashes"].items():
    check(port/"obj"/filename,expected)
check(port/"peg-e",pins["elf_sha256"])
PYOUTPUT
fi
mkdir -p "$port/overlay/app" "$port/overlay/assets/icons" "$port/overlay/system/share/dunit/apps/peg-e" \
    "$port/overlay/system/share/peg-e/icons" "$port/overlay/system/share/licenses/peg-e"
cp "$port/peg-e" "$port/overlay/app/"
cp "$here/dunit.toml" "$port/overlay/system/share/dunit/apps/peg-e/"
cp -a "$port/icons/oxygen/hicolor" "$port/overlay/system/share/peg-e/icons/"
cp "$port"/{COPYING,CREDITS} "$port/overlay/system/share/licenses/peg-e/"
cp "$port/icons/hicolor/64x64/apps/peg-e.png" "$port/overlay/assets/icons/peg-e.png"
printf '%s\n' "Native Peg-E $profile candidate staged; not an installed package."
