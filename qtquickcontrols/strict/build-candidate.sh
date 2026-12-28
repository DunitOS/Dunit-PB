#!/usr/bin/env bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${CONTROLS_WORK:?existing exact Quick build path}" "${CANDIDATE_DIR:?qualified exact QtBase}" "${QT_DECLARATIVE_SRC:?official source tar}" "${CMAKE:?}"
w=$(realpath "$CONTROLS_WORK"); c=$(realpath "$CANDIDATE_DIR")
case "$w/" in "$c/build/"*) ;; *) exit 2;; esac
(cd "$c/build"; sha256sum -c "$here/base-libs.sha256"; sha256sum -c "$here/base-resources.sha256")
(cd "$w/build"; sha256sum -c "$here/quick-pinned.sha256")
printf '%s  %s\n' 91853e52d7ba958bfd85ea46b5efcf4a3b28b02e7bcd0e7c97a7b797ed6d1ecc "$QT_DECLARATIVE_SRC" | sha256sum -c -
export LD_LIBRARY_PATH="$w/host-ext/lib"
for sub in quicklayouts quicktemplates quickcontrolsimpl quickcontrols; do
  if tar tf "$QT_DECLARATIVE_SRC" | grep -Fx "qtdeclarative-everywhere-src-6.12.1/src/$sub/doc/" >/dev/null; then
    tar xf "$QT_DECLARATIVE_SRC" --strip-components=1 -C "$w/source" "qtdeclarative-everywhere-src-6.12.1/src/$sub/doc"
  fi
done
(cd "$w/source"; patch -p1 < "$here/../patches/0001-add-controls-layouts-native.patch")
"$CMAKE" -S "$w/source" -B "$w/build" -DQT_HOST_PATH_CMAKE_DIR="$w/host-ext/lib/cmake" -DFEATURE_quickcontrols2_basic=ON -DFEATURE_quickcontrols2_fusion=OFF -DFEATURE_quickcontrols2_fluentwinui3=OFF -DFEATURE_quickcontrols2_imagine=OFF -DFEATURE_quickcontrols2_material=OFF -DFEATURE_quickcontrols2_universal=OFF -DFEATURE_quickcontrols2_stylekit=OFF -DFEATURE_quickcontrols2_macos=OFF -DFEATURE_quickcontrols2_ios=OFF -DFEATURE_quickcontrols2_windows=OFF
"$CMAKE" --build "$w/build" --target Qml Quick qtquick2plugin qmlplugin modelsplugin -- -n > "$w/controls-old-dryrun.log" 2>&1
grep -qx 'ninja: no work to do.' "$w/controls-old-dryrun.log"
python3 "$here/../prepare-autogen.py" "$w"
"$CMAKE" --build "$w/build" --target QuickLayouts qquicklayoutsplugin QuickTemplates2 qtquicktemplates2plugin QuickControls2Impl qtquickcontrols2implplugin QuickControls2 qtquickcontrols2plugin QuickControls2Basic qtquickcontrols2basicstyleplugin QuickControls2BasicStyleImpl qtquickcontrols2basicstyleimplplugin QuickControls2Native qtquickcontrols2nativestyleplugin -j2
(cd "$w/build"; sha256sum -c "$here/quick-pinned.sha256")
(cd "$c/build"; sha256sum -c "$here/base-libs.sha256"; sha256sum -c "$here/base-resources.sha256")

(cd "$w/build"; sha256sum -c "$here/controls-libs.sha256"; sha256sum -c "$here/controls-resources.sha256")
