#!/usr/bin/env bash
set -euo pipefail
: "${CANDIDATE_DIR:?qualified QtWidgets candidate}"
: "${READBACK_PLUGIN:?qualified owned-copy QPA archive}"
: "${CLIPBOARD_BRIDGE:?qualified sealed bridge static archive}"
: "${DUNIT_OS_ROOT:?published native clipboard integration checkout}"
: "${INPUT_WITNESS_WORK:?new build output directory}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
work=$(realpath "$CANDIDATE_DIR"); build=$(realpath -m "$INPUT_WITNESS_WORK")
[ "$(git -C "$DUNIT_OS_ROOT" rev-parse HEAD)" = d570521eab28c8109678738f56878054e30bb439 ]
[ "$(sha256sum "$READBACK_PLUGIN" |cut -d' ' -f1)" = c296b898122c4931fcf1beba97b1e13d441892650fc6474780a74e4b4024bfad ]
[ "$(sha256sum "$CLIPBOARD_BRIDGE" |cut -d' ' -f1)" = 72440cc9b7e23e23ac7d6e5d51ea56482b4f70d639ddf6cb1c00076b585b946a ]
(cd "$work/build"; sha256sum -c "$work/artifacts.sha256"; sha256sum -c "$here/../../clipboard/resources.sha256")
[ ! -e "$build" ]
case "$build/" in "$work/"*) echo 'output must remain outside Qt candidate' >&2; exit 2;; esac
mkdir -p "$build"
"$work/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit -D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_GUI_LIB -DQT_WIDGETS_LIB -DQT_NO_DEBUG -I"$work/build/include" -I"$work/build/include/QtGui" -I"$work/build/include/QtCore" -I"$work/build/include/QtWidgets" -I"$work/source/mkspecs/dunit-clang" -std=c++20 -O2 -Wall -Wextra -Werror -c "$here/widget_input.cpp" -o "$build/widget_input.o"
mapfile -t resource_rel < <(awk '{print $2}' "$here/../../clipboard/resources.sha256")
resources=();for rel in "${resource_rel[@]}";do resources+=("$work/build/$rel");done
"$work/profile/dunit-runtime-cxx" "$build/widget_input.o" "${resources[@]}" -Wl,--start-group "$READBACK_PLUGIN" "$CLIPBOARD_BRIDGE" "$work/build/lib/libQt6Widgets.a" "$work/build/lib/libQt6Gui.a" "$work/build/lib/libQt6Core.a" "$work/build/lib/libQt6BundledFreetype.a" "$work/build/lib/libQt6BundledHarfbuzz.a" "$work/build/lib/libQt6BundledLibpng.a" "$work/build/lib/libQt6BundledPcre2.a" "$work/build/lib/libQt6BundledZLIB.a" -Wl,--end-group -Wl,--no-undefined -o "$build/widget_input"
python3 "$DUNIT_OS_ROOT/tools/check_userspace_elf.py" "$build/widget_input"
(cd "$build";sha256sum -c <<'PIN'
adf3ed0c6d57910f67835c8fc42e4f34302b569207510eda44815ec0c5b6449d  widget_input
PIN
)
