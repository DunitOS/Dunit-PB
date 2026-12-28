#!/bin/bash
# Stage real Qt generated install exports, never install on host or into system paths.
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${CANDIDATE_DIR:?qualified fresh strict QtBase tree}" "${DUNIT_WORK_ROOT:?isolated writable build workspace}" "${CMAKE:?pinned host CMake executable}"
[ "$#" -eq 2 ] || { echo "usage: install-prefix.sh widgets|quick <new SDK stage>" >&2; exit 2; }
mode=$1; stage=$(realpath -m "$2"); root=$(realpath "$DUNIT_WORK_ROOT"); c=$(realpath "$CANDIDATE_DIR"); base="$c/build"
case "$stage/" in "$root/"*) ;; *) exit 2;; esac
[ "$stage" != "$root" ] && [ ! -e "$stage" ]
[[ "$mode" == widgets || "$mode" == quick ]]
(cd "$base"; sha256sum -c "$here/../qtquick/strict/proofs/base-artifacts.sha256")
mkdir "$stage"
for part in . src src/3rdparty src/3rdparty/pcre2 src/3rdparty/zlib src/3rdparty/freetype src/3rdparty/harfbuzz-ng src/3rdparty/libpng src/corelib src/gui src/widgets; do
  "$CMAKE" -DCMAKE_INSTALL_PREFIX="$stage/target" -DCMAKE_INSTALL_CONFIG_NAME=Release -DCMAKE_INSTALL_LOCAL_ONLY=1 -P "$base/$part/cmake_install.cmake"
done
cp -a "$c/host/host-prefix" "$stage/host"
mkdir "$stage/platform"
cp "$c/qpa-strict/libqdunit_readback.a" "$c/bridge-strict/out/libdunit_qpa_private.a" "$stage/platform/"
cp -a "$c/runtime-packages" "$stage/runtime-packages"
cp "$here/artifact-pins.sha256" "$stage/"
(cd "$stage"; sha256sum -c artifact-pins.sha256)
if [ "$mode" = quick ]; then
  : "${QUICK_WORK:?qualified merged strict QtDeclarative build}"
  q=$(realpath "$QUICK_WORK")
  (cd "$q/build"; sha256sum -c "$here/../qtquick/strict/proofs/qml-artifacts.sha256"; sha256sum -c "$here/../qtquick/strict/proofs/quick-artifacts.sha256"; sha256sum -c "$here/../qtquickcontrols/strict/controls-libs.sha256"; sha256sum -c "$here/../qtquickcontrols/strict/controls-resources.sha256")
  cp -a "$q/host-ext/." "$stage/host/"
  for part in . src src/qmlintegration src/qml src/qmlmeta src/qmlmodels src/quick src/quicklayouts src/quicktemplates src/quickcontrolsimpl src/quickcontrols src/quickcontrols/basic src/quickcontrols/basic/impl src/quickcontrols/native; do
    "$CMAKE" -DCMAKE_INSTALL_PREFIX="$stage/target" -DCMAKE_INSTALL_CONFIG_NAME=Release -DCMAKE_INSTALL_LOCAL_ONLY=1 -P "$q/build/$part/cmake_install.cmake"
  done
  cp "$here/quick-artifact-pins.sha256" "$stage/"
  (cd "$stage"; sha256sum -c artifact-pins.sha256; sha256sum -c quick-artifact-pins.sha256)
fi
# Original generated Qt consumer exports retained. No qmake/global install claim.
