#!/usr/bin/env bash
# Build the actual QtWidgets file dialog witness from verified static libraries
# and scoped-title QPA archives. No host VFS adapter or package install.
set -euo pipefail
: "${CANDIDATE_DIR:?completed QtWidgets candidate}"
: "${DUNIT_OS_ROOT:?published title integration checkout}"
: "${DUNIT_QPA_PLUGIN:?exact title QPA archive}"
: "${DUNIT_QPA_BRIDGE:?exact sealed title bridge archive}"
: "${FILE_DIALOG_WORK:?new separate output directory}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
work=$(realpath "$CANDIDATE_DIR")
os=$(realpath "$DUNIT_OS_ROOT")
build=$(realpath -m "$FILE_DIALOG_WORK")
[ "$(git -C "$os" rev-parse HEAD)" = e67be02270214a561257acc76e6bdbd4564be46b ]
[ -z "$(git -C "$os" status --porcelain --untracked-files=no --ignore-submodules=all)" ]
[ "$(sha256sum "$DUNIT_QPA_PLUGIN" | cut -d' ' -f1)" = ca79aa47fa91ce5fac59a2a4d2b5dbd635adad769809a0a98e6f8de27c456e72 ]
[ "$(sha256sum "$DUNIT_QPA_BRIDGE" | cut -d' ' -f1)" = fe3d23a931f21d2fd43e862eec7ca8743dd677c80c874a42298f191aedb3712a ]
(cd "$work/build" && sha256sum -c "$work/artifacts.sha256" && sha256sum -c "$here/resources.sha256")
[ ! -e "$build" ]
mkdir -p "$build"
"$work/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit \
 -D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_GUI_LIB -DQT_WIDGETS_LIB -DQT_NO_DEBUG \
 -I"$work/build/include" -I"$work/build/include/QtCore" -I"$work/build/include/QtGui" \
 -I"$work/build/include/QtWidgets" -I"$work/source/mkspecs/dunit-clang" \
 -std=c++20 -O2 -Wall -Wextra -Werror -c "$here/tests/qt_filedialog_fixture.cpp" -o "$build/qt_filedialog_fixture.o"
mapfile -t resource_rel < <(awk '{print $2}' "$here/resources.sha256")
resources=()
for rel in "${resource_rel[@]}"; do resources+=("$work/build/$rel"); done
"$work/profile/dunit-runtime-cxx" "$build/qt_filedialog_fixture.o" "${resources[@]}" -Wl,--start-group \
 "$DUNIT_QPA_PLUGIN" "$DUNIT_QPA_BRIDGE" "$work/build/lib/libQt6Widgets.a" "$work/build/lib/libQt6Gui.a" \
 "$work/build/lib/libQt6Core.a" "$work/build/lib/libQt6BundledFreetype.a" "$work/build/lib/libQt6BundledHarfbuzz.a" \
 "$work/build/lib/libQt6BundledLibpng.a" "$work/build/lib/libQt6BundledPcre2.a" "$work/build/lib/libQt6BundledZLIB.a" \
 -Wl,--end-group -Wl,--no-undefined -o "$build/qt_filedialog_fixture"
python3 "$os/tools/check_userspace_elf.py" "$build/qt_filedialog_fixture"
sha256sum "$build/qt_filedialog_fixture"
