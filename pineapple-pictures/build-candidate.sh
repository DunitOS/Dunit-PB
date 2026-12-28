#!/usr/bin/env bash
# Genuine Pineapple Pictures 1.6.1; native Qt static build, minimal screen fallback.
set -euo pipefail
: "${CANDIDATE_DIR:?qualified exact QtConcurrent/Widgets integration profile}" "${DUNIT_OS_ROOT:?Dunit SDK checkout}" "${DUNIT_LLVM_BIN:?exact qualified LLVM tools}" "${PPIC_SRC:?pinned official Pineapple source archive}" "${SVG_HEADERS_BUILD:?actual configured and syncqt-generated QtSvg build}" "${SVG_LIB_ROOT:?exact native QtSvg library artifact root}" "${JPEG_LIB_ROOT:?exact native QtJpeg library artifact root}" "${QPA_PLUGIN:?qualified native QPA readback archive}" "${QPA_BRIDGE:?qualified native QPA bridge archive}" "${LRELEASE_ROOT:?verified host Qt 6.12.1 lrelease package}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
c=$(realpath "$CANDIDATE_DIR"); b="$c/build"; os=$(realpath "$DUNIT_OS_ROOT"); src=$(realpath "$PPIC_SRC"); svg=$(realpath "$SVG_HEADERS_BUILD"); sl=$(realpath "$SVG_LIB_ROOT"); jl=$(realpath "$JPEG_LIB_ROOT"); plugin=$(realpath "$QPA_PLUGIN"); bridge=$(realpath "$QPA_BRIDGE"); lr=$(realpath "$LRELEASE_ROOT")
(cd "$b"; sha256sum --quiet -c "$here/proofs/qt-static-inputs.sha256")
(cd "$lr"; sha256sum --quiet -c "$here/proofs/lrelease-host.sha256")
"$lr/lrelease" -version 2>&1 | grep -Fx 'lrelease version 6.12.1'
python3 - "$here" "$os" "$src" "$svg" "$sl" "$jl" "$plugin" "$bridge" <<'PY'
import hashlib,json,sys
from pathlib import Path
here,os,src,svg,sl,jl,plugin,bridge=map(Path,sys.argv[1:]); pins=json.loads((here/'proofs/link-inputs.json').read_text())
def check(p,h):
 if hashlib.sha256(p.read_bytes()).hexdigest()!=h:raise SystemExit('unqualified native input: '+str(p))
check(src,pins['source_archive_sha256']);check(here/'patches/0001-screen-fallback.patch',pins['screen_patch_sha256']);check(svg/'config.summary',pins['svg_config_summary_sha256'])
for p,h in pins['sdk_files'].items():check(os/p,h)
for p in (sl/'lib/libQt6Svg.a',sl/'lib/libQt6SvgWidgets.a',sl/'plugins/imageformats/libqsvg.a',jl/'lib/libQt6BundledLibjpeg.a',jl/'plugins/imageformats/libqjpeg.a',plugin,bridge):check(p,pins['pinned_libraries'][p.name])
for n in ('QtSvg','QtSvgWidgets'):
 if not (svg/'include'/n/n).is_file():raise SystemExit('native syncqt headers missing: '+n)
PY
name=${PPIC_BUILD_NAME:-pineapple-port}; [[ "$name" =~ ^pineapple-port([_-][a-zA-Z0-9_-]+)?$ ]]; p="$c/$name"; [ ! -e "$p" ] || { echo 'candidate exists; use fresh name' >&2; exit 1; }
mkdir -p "$p/obj" "$p/svg-headers" "$p/pinned"
tar xzf "$src" --strip-components=1 -C "$p"
(cd "$p"; patch -p1 < "$here/patches/0001-screen-fallback.patch")
cp -a "$svg/include/QtSvg" "$svg/include/QtSvgWidgets" "$p/svg-headers/"
cp "$sl/lib/libQt6Svg.a" "$sl/lib/libQt6SvgWidgets.a" "$sl/plugins/imageformats/libqsvg.a" "$jl/lib/libQt6BundledLibjpeg.a" "$jl/plugins/imageformats/libqjpeg.a" "$plugin" "$bridge" "$p/pinned/"
python3 - "$here" "$p" <<'PY'
import hashlib,json,sys
from pathlib import Path
here,p=map(Path,sys.argv[1:]);pins=json.loads((here/'proofs/link-inputs.json').read_text())
for n,h in pins['pinned_libraries'].items():
 if hashlib.sha256((p/'pinned'/n).read_bytes()).hexdigest()!=h:raise SystemExit('staging differs: '+n)
if hashlib.sha256((p/'LICENSE').read_bytes()).hexdigest()!=pins['upstream_license_sha256']:raise SystemExit('license differs')
PY
printf '#include <QtPlugin>\nQ_IMPORT_PLUGIN(QDunitIntegrationPlugin)\nQ_IMPORT_PLUGIN(QSvgPlugin)\nQ_IMPORT_PLUGIN(QJpegPlugin)\n' > "$p/static-platform.cpp"
h="$c/host/host-prefix/libexec"; cxx="$c/profile/dunit-runtime-cxx"; export DUNIT_LLVM_BIN
inc=(-I"$b/include" -I"$b/include/QtCore" -I"$b/include/QtGui" -I"$b/include/QtWidgets" -I"$p/svg-headers" -I"$p/svg-headers/QtSvg" -I"$p/svg-headers/QtSvgWidgets" -I"$p/app" -I"$p/obj" -I"$c/mkspecs/dunit-clang")
def=(-D__dunit__=1 -D_GNU_SOURCE=1 -D_LARGEFILE64_SOURCE -D_LARGEFILE_SOURCE -DQT_STATIC -DQT_CORE_LIB -DQT_GUI_LIB -DQT_WIDGETS_LIB -DQT_SVG_LIB -DQT_SVGWIDGETS_LIB -DQT_NO_DEBUG '-DPPIC_VERSION_STRING="1.6.1"' -DTRANSLATION_RESOURCE_EMBEDDING)
flags=(-std=c++20 -O2 -fPIC -DNDEBUG -ffunction-sections -fdata-sections)
compile() { src=$1; echo "Compile $(basename "$src")"; "$cxx" "${flags[@]}" "${def[@]}" "${inc[@]}" -c "$src" -o "$p/obj/$(basename "$src" .cpp).o"; }
for header in "$p"/app/*.h; do if grep -q Q_OBJECT "$header"; then "$h/moc" "${def[@]}" "${inc[@]}" "$header" -o "$p/obj/moc_$(basename "$header" .h).cpp"; fi; done
SOURCE_DATE_EPOCH=1784812256 "$h/rcc" --name resources "$p/assets/resources.qrc" -o "$p/obj/qrc_resources.cpp"
mkdir -p "$p/obj/i18n"
for ts in "$p"/app/translations/*.ts; do "$lr/lrelease" "$ts" -qm "$p/obj/i18n/$(basename "$ts" .ts).qm"; done
{ echo '<RCC><qresource prefix="/i18n">'; for qm in "$p"/obj/i18n/*.qm; do basename=$(basename "$qm"); printf '<file alias="%s">i18n/%s</file>\n' "$basename" "$basename"; done; echo '</qresource></RCC>'; } > "$p/obj/translations.qrc"
SOURCE_DATE_EPOCH=1784812256 "$h/rcc" --name translations "$p/obj/translations.qrc" -o "$p/obj/qrc_translations.cpp"
pids=(); for source in "$p"/app/*.cpp "$p"/obj/moc_*.cpp "$p"/obj/qrc_*.cpp "$p/static-platform.cpp"; do compile "$source" & pids+=("$!"); if (( ${#pids[@]} >= 2 )); then for pid in "${pids[@]}"; do wait "$pid"; done; pids=(); fi; done; for pid in "${pids[@]}"; do wait "$pid"; done
widgets_resources=("$b"/src/widgets/CMakeFiles/Widgets_resources_*.dir/.qt/rcc/qrc_*init.cpp.o)
gui_resources=("$b"/src/gui/CMakeFiles/Gui_resources_*.dir/.qt/rcc/qrc_*init.cpp.o)
[[ "${#widgets_resources[@]}" -eq 4 && "${#gui_resources[@]}" -eq 2 ]]
"$cxx" -o "$p/ppic" "$p"/obj/*.o "${widgets_resources[@]}" "${gui_resources[@]}" -Wl,--start-group "$p/pinned/libqdunit_readback.a" "$p/pinned/libdunit_qpa_private.a" "$p/pinned/libqsvg.a" "$p/pinned/libqjpeg.a" "$p/pinned/libQt6SvgWidgets.a" "$p/pinned/libQt6Svg.a" "$p/pinned/libQt6BundledLibjpeg.a" "$b/lib/libQt6Widgets.a" "$b/lib/libQt6Gui.a" "$b/lib/libQt6Core.a" "$b/lib/libQt6BundledHarfbuzz.a" "$b/lib/libQt6BundledFreetype.a" "$b/lib/libQt6BundledLibpng.a" "$b/lib/libQt6BundledZLIB.a" "$b/lib/libQt6BundledPcre2.a" -Wl,--end-group -Wl,--no-undefined
python3 "$os/tools/check_userspace_elf.py" "$p/ppic"
python3 - "$here" "$p" <<'PY'
import hashlib,json,sys
from pathlib import Path
here,p=map(Path,sys.argv[1:]);pins=json.loads((here/'proofs/link-inputs.json').read_text())
assert set(f.name for f in (p/'obj').glob('*.o'))==set(pins['application_objects'])
for n,h in pins['application_objects'].items():
 if hashlib.sha256((p/'obj'/n).read_bytes()).hexdigest()!=h:raise SystemExit('object differs: '+n)
if hashlib.sha256((p/'ppic').read_bytes()).hexdigest()!=pins['app_sha256']:raise SystemExit('native app differs')
PY
mkdir -p "$p/overlay/app" "$p/overlay/assets/icons" "$p/overlay/system/share/dunit/apps/pineapple" "$p/overlay/system/share/licenses/pineapple-pictures"
cp "$p/ppic" "$p/overlay/app/"; cp "$here/dunit.toml" "$p/overlay/system/share/dunit/apps/pineapple/"; cp "$p/LICENSE" "$p/overlay/system/share/licenses/pineapple-pictures/"; cp -a "$p/LICENSES" "$p/overlay/system/share/licenses/pineapple-pictures/"
python3 - "$p" <<'PY'
from pathlib import Path
import sys
from PIL import Image
p=Path(sys.argv[1]); im=Image.open(p/'assets/icons/app-icon.ico').convert('RGBA').resize((64,64),Image.Resampling.LANCZOS);im.save(p/'overlay/assets/icons/pineapple.png')
PY
sha256sum "$p/ppic" "$p/obj/"*.o
printf '%s\n' 'Exact native Pineapple candidate staged, not installed.'
