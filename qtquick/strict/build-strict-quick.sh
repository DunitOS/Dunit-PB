#!/usr/bin/env bash
# Extension of already exact QtQml interpreter candidate, without rebuilding its library.
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${QUICK_WORK:?existing interpreter-only QML build path}" "${CANDIDATE_DIR:?qualified exact QtBase}" "${QT_DECLARATIVE_SRC:?official source tar}" "${QT_BASE_HOST:?official host QtBase}" "${QT_SHADERTOOLS_HOST:?official matching host package}" "${CMAKE:?}"
w=$(realpath "$QUICK_WORK"); c=$(realpath "$CANDIDATE_DIR")
case "$w/" in "$c/build/"*) ;; *) exit 2;; esac
(cd "$c/build"; sha256sum -c "$here/proofs/base-artifacts.sha256")
printf '%s  %s\n' \
 ae47357419dc913cc35322662e4854fc3def52eced04999e68688150c413a75c "$w/build/lib/libQt6Qml.a" \
 91853e52d7ba958bfd85ea46b5efcf4a3b28b02e7bcd0e7c97a7b797ed6d1ecc "$QT_DECLARATIVE_SRC" \
 4d788ab11c38af56f0d6fead23cf6e133e5fb9c8c31ffe41bfc1df2a21c1dc39 "$QT_BASE_HOST" \
 2bedd95167d4af3ae0fde66bcf018cc464ebad151d4c9cbd6a085c1b807f43fb "$QT_SHADERTOOLS_HOST" | sha256sum -c -
mkdir "$w/pinned-qml"; cp "$w/build/lib/libQt6Qml.a" "$w/pinned-qml/"
python3 "$here/../extract-shader-host.py" "$QT_SHADERTOOLS_HOST" "$w/host-ext"
python3 "$here/../extract-dbus-host.py" "$QT_BASE_HOST" "$w/host-ext"
export LD_LIBRARY_PATH="$w/host-ext/lib"
"$w/host-ext/bin/qsb" --version
for sub in qmlmodels quick; do
 tar xf "$QT_DECLARATIVE_SRC" --strip-components=1 -C "$w/source" "qtdeclarative-everywhere-src-6.12.1/src/$sub/doc"
done
(cd "$w/source"; patch -p1 < "$here/../patches/0001-upstream-quick-native-candidate.patch")
(cd "$w"; sha256sum -c "$here/proofs/quick-setup-pins.sha256")
"$CMAKE" -S "$w/source" -B "$w/build" -DQT_HOST_PATH_CMAKE_DIR="$w/host-ext/lib/cmake" -DQt6ShaderToolsTools_DIR="$w/host-ext/lib/cmake/Qt6ShaderToolsTools" -DFEATURE_quick_animatedimage=OFF -DFEATURE_quick_canvas=OFF -DFEATURE_quick_designer=OFF -DFEATURE_quick_dialogs=OFF -DFEATURE_quick_particles=OFF -DFEATURE_quick_shadereffect=OFF -DFEATURE_quick_sprite=OFF -DFEATURE_quick_draganddrop=OFF
"$CMAKE" --build "$w/build" --target Qml -- -n > "$w/quick-qml-dryrun.log" 2>&1
grep -qx 'ninja: no work to do.' "$w/quick-qml-dryrun.log"
"$CMAKE" --build "$w/build" --target Quick qtquick2plugin qmlplugin modelsplugin -- -n > "$w/quick-dryrun.log" 2>&1
if grep -E 'Linking CXX static library lib/libQt6Qml\.a|Building CXX object src/qml/CMake' "$w/quick-dryrun.log"; then
    echo 'refusing to rebuild prior exact Qml objects' >&2
    exit 2
fi
# Pre-create only expected generated Autogen directories for static plugin/resource init.
mkdir -p "$w/build/src/qmlmodels/"{modelsplugin,QmlModels}_autogen/include "$w/build/src/qmlmeta/"{qmlplugin,QmlMeta}_autogen/include "$w/build/src/quick/"{qtquick2plugin,Quick}_autogen/include
resources=();for i in {1..16}; do resources+=("Quick_resources_$i"); done
"$CMAKE" --build "$w/build" --target Quick qtquick2plugin qmlplugin modelsplugin "${resources[@]}" -j2
cmp "$w/pinned-qml/libQt6Qml.a" "$w/build/lib/libQt6Qml.a"
(cd "$c/build"; sha256sum -c "$here/proofs/base-artifacts.sha256")

(cd "$w/build"; sha256sum -c "$here/proofs/qml-artifacts.sha256"; sha256sum -c "$here/proofs/quick-artifacts.sha256")
