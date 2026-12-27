#!/usr/bin/env bash
# Independent opt-in raster snapshot profile; use unchanged scoped clipboard ABI.
set -euo pipefail
: "${CANDIDATE_DIR:?qualified QtWidgets candidate}"
: "${DUNIT_LLVM_BIN:?qualified LLVM tools}"
: "${READBACK_WORK:?new build output directory}"
: "${CLIPBOARD_BRIDGE:?exact qualified scoped clipboard bridge static archive}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
base="$here/../clipboard/plugin"
work=$(realpath "$CANDIDATE_DIR")
build=$(realpath -m "$READBACK_WORK")
bridge=$(realpath "$CLIPBOARD_BRIDGE")
[ "$(sha256sum "$bridge"|cut -d' ' -f1)" = 72440cc9b7e23e23ac7d6e5d51ea56482b4f70d639ddf6cb1c00076b585b946a ]
(cd "$work/build"; sha256sum -c "$work/artifacts.sha256")
(cd "$base"; sha256sum -c <<'PIN'
433f19d3270e87418dcc1aa63b6d82b7d3d753b5c0d653e6837ea10530a6817e  CMakeLists.txt
1915945fb0da62b39f027006f7d5431ba03d22687a763464a4ac76730d45bb9c  dunit.json
fa01acf3d1b61a8609acd2826cac6d76e7542849a0b60fd6984bc50fe3eb81e9  dunit_qpa_private.h
58a5270c3e6f2f80a69a8ecdaa57ee5d96279675ed4e38b3c9b4cca7b8b81885  qdunit.cpp
PIN
)
case "$build/" in "$work/"*) echo 'output must remain outside Qt candidate' >&2; exit 2;; esac
[ ! -e "$build" ]
mkdir -p "$build/plugin"
cp "$base/"{CMakeLists.txt,dunit.json,dunit_qpa_private.h,qdunit.cpp} "$build/plugin/"
(cd "$build/plugin"; patch --batch -p1 < "$here/owned-snapshot.patch")
plugin="$build/plugin"
[ "$(sha256sum "$plugin/qdunit.cpp"|cut -d' ' -f1)" = 91f4fe3f316f8e18c2b88fd2044b56f2ff07080821dadc4d020782a5e29f385b ]
inc=(-I"$build" -I"$plugin" -I"$work/build/include" -I"$work/build/include/QtCore" -I"$work/build/include/QtCore/6.12.1" -I"$work/build/include/QtCore/6.12.1/QtCore" -I"$work/build/include/QtGui" -I"$work/build/include/QtGui/6.12.1" -I"$work/build/include/QtGui/6.12.1/QtGui" -I"$work/source/mkspecs/dunit-clang" -I"$work/build/src/corelib" -I"$work/build/src/gui" -I"$work/source/src/3rdparty/freetype/include")
defs=(-DQT_CORE_LIB -DQT_GUI_LIB -DQT_NO_DEBUG -DQT_PLUGIN -DQT_STATICPLUGIN -D__dunit__=1 -D_GNU_SOURCE=1)
"$work/host/host-prefix/libexec/moc" "${defs[@]}" "${inc[@]}" "$plugin/qdunit.cpp" -o "$build/qdunit.moc"
"$work/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit "${defs[@]}" "${inc[@]}" \
 -DNDEBUG -O2 -std=c++17 -fPIC -fvisibility=hidden -fvisibility-inlines-hidden -Wall -Wextra -Werror \
 -ffunction-sections -fdata-sections -c "$plugin/qdunit.cpp" -o "$build/qdunit.o"
"$DUNIT_LLVM_BIN/llvm-ar" rcsD "$build/libqdunit_readback.a" "$build/qdunit.o"
(cd "$build"; sha256sum -c <<'PIN'
c296b898122c4931fcf1beba97b1e13d441892650fc6474780a74e4b4024bfad  libqdunit_readback.a
PIN
)
