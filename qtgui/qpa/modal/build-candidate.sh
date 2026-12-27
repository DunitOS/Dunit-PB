#!/usr/bin/env bash
# Build the isolated static modal-surface candidate from verified QtGui artifacts.
set -euo pipefail
: "${CANDIDATE_DIR:?completed QtWidgets candidate directory}"
: "${DUNIT_OS_ROOT:?exact DunitOS source checkout}"
: "${DUNIT_LLVM_BIN:?qualified LLVM bin directory}"
: "${MODAL_WORK:?new output directory outside the completed QtWidgets candidate}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
work=$(realpath "$CANDIDATE_DIR")
os=$(realpath "$DUNIT_OS_ROOT")
build=$(realpath -m "$MODAL_WORK")
[ "$(git -C "$os" rev-parse HEAD)" = 9d918085ec4a407ab48611904bf700f1ffd8c858 ]
[ -z "$(git -C "$os" status --porcelain --untracked-files=no --ignore-submodules=all)" ]
[ "$(rustc --version --verbose | sed -n 's/^commit-hash: //p')" = 6f5af70d544a37fcfaffeca6e18b7dd13ba9deaf ]
(cd "$work/build" && sha256sum -c "$work/artifacts.sha256")
case "$build/" in "$work/"*) echo 'output must be separate from Qt candidate' >&2; exit 2;; esac
[ ! -e "$build" ]
mkdir -p "$build/bridge/snapshot"
cp "$here/bridge/"{Cargo.toml,Cargo.lock,seal.sh,staticlib.ld} "$build/bridge"
cp -a "$here/bridge/src" "$build/bridge/"
git -C "$os" archive HEAD runtime userspace abi protocols images | tar -xf - -C "$build/bridge/snapshot"
export DUNIT_LLD="$DUNIT_LLVM_BIN/ld.lld"
cargo test --manifest-path "$build/bridge/Cargo.toml" --lib --locked --offline
sysroot=$(rustc --print sysroot)
cargo_home=$(realpath "${CARGO_HOME:-$HOME/.cargo}")
export RUSTFLAGS="--remap-path-prefix=$build/bridge=/dunit/qpa-modal --remap-path-prefix=$sysroot=/rust-toolchain --remap-path-prefix=$cargo_home=/cargo"
export CARGO_INCREMENTAL=0
(cd "$build/bridge"
 cargo build --manifest-path Cargo.toml --release --target snapshot/userspace/x86_64-unknown-none.json \
  -Z build-std=core,alloc -Z build-std-features=compiler-builtins-mem -Z json-target-spec --locked --offline)
"$build/bridge/seal.sh"
plugin="$here/plugin"
inc=(-I"$build" -I"$plugin" -I"$work/build/include" -I"$work/build/include/QtCore" -I"$work/build/include/QtCore/6.12.1" -I"$work/build/include/QtCore/6.12.1/QtCore" -I"$work/build/include/QtGui" -I"$work/build/include/QtGui/6.12.1" -I"$work/build/include/QtGui/6.12.1/QtGui" -I"$work/source/mkspecs/dunit-clang" -I"$work/build/src/corelib" -I"$work/build/src/gui" -I"$work/source/src/3rdparty/freetype/include")
defs=(-DQT_CORE_LIB -DQT_GUI_LIB -DQT_NO_DEBUG -DQT_PLUGIN -DQT_STATICPLUGIN -D__dunit__=1 -D_GNU_SOURCE=1)
"$work/host/host-prefix/libexec/moc" "${defs[@]}" "${inc[@]}" "$plugin/qdunit.cpp" -o "$build/qdunit.moc"
"$work/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit "${defs[@]}" "${inc[@]}" \
 -DNDEBUG -O2 -std=c++17 -fPIC -fvisibility=hidden -fvisibility-inlines-hidden -Wall -Wextra -Werror \
 -ffunction-sections -fdata-sections -c "$plugin/qdunit.cpp" -o "$build/qdunit.o"
"$DUNIT_LLVM_BIN/llvm-ar" rcsD "$build/libqdunit_modal.a" "$build/qdunit.o"
"$work/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit -D__dunit__=1 -D_GNU_SOURCE=1 \
 -DQT_CORE_LIB -DQT_GUI_LIB -DQT_WIDGETS_LIB -DQT_NO_DEBUG -I"$work/build/include" -I"$work/build/include/QtGui" \
 -I"$work/build/include/QtCore" -I"$work/build/include/QtWidgets" -I"$work/source/mkspecs/dunit-clang" \
 -std=c++20 -O2 -Wall -Wextra -Werror -c "$here/tests/qt_modal_fixture.cpp" -o "$build/qt_modal_fixture.o"
# Static Qt resource initialization objects, in the same fixed order as
# the qualified QtWidgets build. Require exact measured hashes.
(cd "$work/build" && sha256sum -c "$here/resources.sha256")
mapfile -t resource_rel < <(awk '{print $2}' "$here/resources.sha256")
resources=()
for rel in "${resource_rel[@]}"; do resources+=("$work/build/$rel"); done
"$work/profile/dunit-runtime-cxx" "$build/qt_modal_fixture.o" "${resources[@]}" -Wl,--start-group \
 "$build/libqdunit_modal.a" "$build/bridge/out/libdunit_qpa_private.a" "$work/build/lib/libQt6Widgets.a" "$work/build/lib/libQt6Gui.a" \
 "$work/build/lib/libQt6Core.a" "$work/build/lib/libQt6BundledFreetype.a" "$work/build/lib/libQt6BundledHarfbuzz.a" \
 "$work/build/lib/libQt6BundledLibpng.a" "$work/build/lib/libQt6BundledPcre2.a" "$work/build/lib/libQt6BundledZLIB.a" \
 -Wl,--end-group -Wl,--no-undefined -o "$build/qt_modal_fixture"
python3 "$os/tools/check_userspace_elf.py" "$build/qt_modal_fixture"
"$work/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit -D__dunit__=1 -D_GNU_SOURCE=1 \
 -DQT_CORE_LIB -DQT_GUI_LIB -DQT_WIDGETS_LIB -DQT_NO_DEBUG -I"$work/build/include" -I"$work/build/include/QtGui" \
 -I"$work/build/include/QtCore" -I"$work/build/include/QtWidgets" -I"$work/source/mkspecs/dunit-clang" \
 -std=c++20 -O2 -Wall -Wextra -Werror -c "$here/tests/qt_qmenu_regression.cpp" -o "$build/qt_qmenu_regression.o"
"$work/profile/dunit-runtime-cxx" "$build/qt_qmenu_regression.o" "${resources[@]}" -Wl,--start-group \
 "$build/libqdunit_modal.a" "$build/bridge/out/libdunit_qpa_private.a" "$work/build/lib/libQt6Widgets.a" "$work/build/lib/libQt6Gui.a" \
 "$work/build/lib/libQt6Core.a" "$work/build/lib/libQt6BundledFreetype.a" "$work/build/lib/libQt6BundledHarfbuzz.a" \
 "$work/build/lib/libQt6BundledLibpng.a" "$work/build/lib/libQt6BundledPcre2.a" "$work/build/lib/libQt6BundledZLIB.a" \
 -Wl,--end-group -Wl,--no-undefined -o "$build/qt_qmenu_regression"
python3 "$os/tools/check_userspace_elf.py" "$build/qt_qmenu_regression"
(cd "$build" && sha256sum libqdunit_modal.a bridge/out/libdunit_qpa_private.a qt_modal_fixture qt_qmenu_regression > artifacts.sha256)
