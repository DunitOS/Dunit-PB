#!/bin/bash
# Stage real Qt generated install exports, never install on host or into system paths.
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${CANDIDATE_DIR:?qualified fresh strict QtBase tree}" "${DUNIT_WORK_ROOT:?isolated writable build workspace}" "${CMAKE:?pinned host CMake executable}"
[ "$#" -eq 2 ] || { echo "usage: install-prefix.sh widgets|quick|desktop|combined|combined-desktop <new SDK stage>" >&2; exit 2; }
mode=$1; stage=$(realpath -m "$2"); root=$(realpath "$DUNIT_WORK_ROOT"); c=$(realpath "$CANDIDATE_DIR"); base="$c/build"
case "$stage/" in "$root/"*) ;; *) exit 2;; esac
[ "$stage" != "$root" ] && [ ! -e "$stage" ]
[[ "$mode" == widgets || "$mode" == quick || "$mode" == desktop || "$mode" == combined || "$mode" == combined-desktop ]]
base_pins=artifact-pins.sha256
quick_pins=quick-artifact-pins.sha256
if [[ "$mode" == combined || "$mode" == combined-desktop ]]; then
  base_pins=combined-artifact-pins.sha256
  quick_pins=combined-quick-artifact-pins.sha256
  (cd "$base"; sha256sum -c "$here/../qtquick/combined/base-artifacts.sha256"; sha256sum -c "$here/../qtquick/combined/base-resources.sha256")
else
  (cd "$base"; sha256sum -c "$here/../qtquick/strict/proofs/base-artifacts.sha256")
fi
mkdir "$stage"
for part in . src src/3rdparty src/3rdparty/pcre2 src/3rdparty/zlib src/3rdparty/freetype src/3rdparty/harfbuzz-ng src/3rdparty/libpng src/corelib src/gui src/widgets; do
  "$CMAKE" -DCMAKE_INSTALL_PREFIX="$stage/target" -DCMAKE_INSTALL_CONFIG_NAME=Release -DCMAKE_INSTALL_LOCAL_ONLY=1 -P "$base/$part/cmake_install.cmake"
done
if [[ "$mode" == combined || "$mode" == combined-desktop ]]; then
  "$CMAKE" -DCMAKE_INSTALL_PREFIX="$stage/target" -DCMAKE_INSTALL_CONFIG_NAME=Release -DCMAKE_INSTALL_LOCAL_ONLY=1 -P "$base/src/concurrent/cmake_install.cmake"
fi
cp -a "$c/host/host-prefix" "$stage/host"
mkdir "$stage/platform"
cp "$c/qpa-strict/libqdunit_readback.a" "$c/bridge-strict/out/libdunit_qpa_private.a" "$stage/platform/"
cp -a "$c/runtime-packages" "$stage/runtime-packages"
cp "$here/$base_pins" "$stage/artifact-pins.sha256"
(cd "$stage"; sha256sum -c artifact-pins.sha256)
if [ "$mode" != widgets ]; then
  : "${QUICK_WORK:?qualified merged strict QtDeclarative build}"
  q=$(realpath "$QUICK_WORK")
  if [[ "$mode" == combined || "$mode" == combined-desktop ]]; then
    (cd "$q/build"; sha256sum -c "$here/../qtquick/combined/fresh-artifacts.sha256")
  else
    (cd "$q/build"; sha256sum -c "$here/../qtquick/strict/proofs/qml-artifacts.sha256"; sha256sum -c "$here/../qtquick/strict/proofs/quick-artifacts.sha256"; sha256sum -c "$here/../qtquickcontrols/strict/controls-libs.sha256"; sha256sum -c "$here/../qtquickcontrols/strict/controls-resources.sha256")
  fi
  cp -a "$q/host-ext/." "$stage/host/"
  for part in . src src/qmlintegration src/qml src/qmlmeta src/qmlmodels src/quick src/quicklayouts src/quicktemplates src/quickcontrolsimpl src/quickcontrols src/quickcontrols/basic src/quickcontrols/basic/impl src/quickcontrols/native; do
    "$CMAKE" -DCMAKE_INSTALL_PREFIX="$stage/target" -DCMAKE_INSTALL_CONFIG_NAME=Release -DCMAKE_INSTALL_LOCAL_ONLY=1 -P "$q/build/$part/cmake_install.cmake"
  done
  cp "$here/$quick_pins" "$stage/quick-artifact-pins.sha256"
  (cd "$stage"; sha256sum -c artifact-pins.sha256; sha256sum -c quick-artifact-pins.sha256)
fi
# Original generated Qt consumer exports retained. No qmake/global install claim.

if [[ "$mode" == desktop || "$mode" == combined-desktop ]]; then
  : "${PRINT_WORK:?qualified strict PrintSupport build}" "${SVG_WORK:?qualified strict Svg build}" "${UITOOLS_WORK:?qualified strict UiTools build}"
  p=$(realpath "$PRINT_WORK"); s=$(realpath "$SVG_WORK"); u=$(realpath "$UITOOLS_WORK")
  (cd "$p/build"; sha256sum -c "$here/../qtprintsupport/strict/module-artifacts.sha256")
  (cd "$s/build"; sha256sum -c "$here/../qtsvg/strict/module-artifacts.sha256")
  (cd "$u/build"; sha256sum -c "$here/../qtuitools/module-artifacts.sha256")
  for part in . src src/printsupport; do
    "$CMAKE" -DCMAKE_INSTALL_PREFIX="$stage/target" -DCMAKE_INSTALL_CONFIG_NAME=Release -DCMAKE_INSTALL_LOCAL_ONLY=1 -P "$p/build/$part/cmake_install.cmake"
  done
  # The generated upstream Svg top-level install assembles SPDX SBOM.
  # Install actual modules/plugins first, then execute the top-level script.
  for part in src src/svg src/svgwidgets src/plugins src/plugins/imageformats src/plugins/imageformats/svg src/plugins/iconengines src/plugins/iconengines/svgiconengine .; do
    "$CMAKE" -DCMAKE_INSTALL_PREFIX="$stage/target" -DCMAKE_INSTALL_CONFIG_NAME=Release -DCMAKE_INSTALL_LOCAL_ONLY=1 -P "$s/build/$part/cmake_install.cmake"
  done
  for part in . src src/uiplugin src/uitools; do
    "$CMAKE" -DCMAKE_INSTALL_PREFIX="$stage/target" -DCMAKE_INSTALL_CONFIG_NAME=Release -DCMAKE_INSTALL_LOCAL_ONLY=1 -P "$u/build/$part/cmake_install.cmake"
  done
  cp "$here/"{extra-artifact-pins.sha256,uitools-artifact-pins.sha256} "$stage/"
  (cd "$stage"; sha256sum -c artifact-pins.sha256; sha256sum -c quick-artifact-pins.sha256; sha256sum -c extra-artifact-pins.sha256; sha256sum -c uitools-artifact-pins.sha256)
fi
