#!/usr/bin/env bash
# Build the private native QPA plugin on a completed QtGui candidate.
set -euo pipefail
: "${CANDIDATE_DIR:?completed QtGui candidate directory}"
: "${DUNIT_OS_ROOT:?exact DunitOS source checkout}"
: "${DUNIT_LLVM_BIN:?qualified LLVM bin directory}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
work=$(realpath "$CANDIDATE_DIR")
os=$(realpath "$DUNIT_OS_ROOT")
[ "$(git -C "$os" rev-parse HEAD)" = b6dc60e45cde0da3fe4bfb00864a19410a33bb77 ]
[ -z "$(git -C "$os" status --porcelain --untracked-files=no --ignore-submodules=all)" ]
[ "$(rustc --version --verbose | sed -n 's/^commit-hash: //p')" = 6f5af70d544a37fcfaffeca6e18b7dd13ba9deaf ]
(cd "$work/build" && sha256sum -c "$work/artifacts.sha256")
[ ! -e "$work/qpa-bridge" ] && [ ! -e "$work/source/src/plugins/platforms/dunit" ]
mkdir "$work/qpa-bridge"
cp -a "$here/bridge/." "$work/qpa-bridge/"
mkdir "$work/qpa-bridge/snapshot"
cp -a "$os"/{runtime,userspace,abi,protocols,images} "$work/qpa-bridge/snapshot/"
export DUNIT_LLD="$DUNIT_LLVM_BIN/ld.lld"
export DUNIT_LLVM_BIN
cargo test --manifest-path "$work/qpa-bridge/Cargo.toml" --lib --locked --offline
# Keep path-dependency identities rooted under one manifest and remap only
# source/toolchain path prefixes. Diagnostics retain meaningful locations.
sysroot=$(rustc --print sysroot)
cargo_home=$(realpath "${CARGO_HOME:-$HOME/.cargo}")
export RUSTFLAGS="--remap-path-prefix=$work/qpa-bridge=/dunit/qpa-private --remap-path-prefix=$sysroot=/rust-toolchain --remap-path-prefix=$cargo_home=/cargo"
export CARGO_INCREMENTAL=0
(cd "$work/qpa-bridge"
 cargo build --manifest-path Cargo.toml --release \
    --target snapshot/userspace/x86_64-unknown-none.json \
    -Z build-std=core,alloc -Z build-std-features=compiler-builtins-mem -Z json-target-spec --locked --offline)
"$work/qpa-bridge/seal.sh"
mkdir "$work/source/src/plugins/platforms/dunit"
cp "$here/plugin/"* "$work/source/src/plugins/platforms/dunit/"
printf '\nif(DUNIT)\n    add_subdirectory(dunit)\nendif()\n' >> "$work/source/src/plugins/platforms/CMakeLists.txt"
ninja -C "$work/build" -j "${JOBS:-4}" QDunitIntegrationPlugin
cp "$work/qpa-bridge/out/libdunit_qpa_private.a" "$work/build/lib/"
cp "$here/tests/qtqpa_fixture.cpp" "$work/build/"
cd "$work/build"
"$work/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit \
    -D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_GUI_LIB -DQT_NO_DEBUG \
    -Iinclude -Iinclude/QtGui -Iinclude/QtCore -I../source/mkspecs/dunit-clang \
    -std=c++20 -O2 -Wall -Wextra -Werror -c qtqpa_fixture.cpp -o qtqpa_fixture.o
"$work/profile/dunit-runtime-cxx" qtqpa_fixture.o -Wl,--start-group \
    plugins/platforms/libqdunit.a lib/libdunit_qpa_private.a lib/libQt6Gui.a lib/libQt6Core.a \
    lib/libQt6BundledFreetype.a lib/libQt6BundledHarfbuzz.a lib/libQt6BundledLibpng.a \
    lib/libQt6BundledPcre2.a lib/libQt6BundledZLIB.a -Wl,--end-group -Wl,--no-undefined -o qtqpa_fixture
sha256sum plugins/platforms/libqdunit.a lib/libdunit_qpa_private.a qtqpa_fixture > "$work/qpa-artifacts.sha256"
printf '%s\n' 'Single native XRGB top-level candidate; not an installed Qt QPA package.'
