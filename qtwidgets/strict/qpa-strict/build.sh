#!/bin/bash
set -euo pipefail
p=$(cd "$(dirname "$0")" && pwd); w=$(cd "$p/.." && pwd); : "${DUNIT_LLVM_BIN:?}"; plugin="$p/plugin"; cd "$w"
inc=(-I"$p" -I"$plugin" -I"$w/build/include" -I"$w/build/include/QtCore" -I"$w/build/include/QtCore/6.12.1" -I"$w/build/include/QtCore/6.12.1/QtCore" -I"$w/build/include/QtGui" -I"$w/build/include/QtGui/6.12.1" -I"$w/build/include/QtGui/6.12.1/QtGui" -I"$w/source/mkspecs/dunit-clang" -I"$w/build/src/corelib" -I"$w/build/src/gui" -I"$w/source/src/3rdparty/freetype/include")
defs=(-DQT_CORE_LIB -DQT_GUI_LIB -DQT_NO_DEBUG -DQT_PLUGIN -DQT_STATICPLUGIN -D__dunit__=1 -D_GNU_SOURCE=1)
"$w/host/host-prefix/libexec/moc" "${defs[@]}" "${inc[@]}" "$plugin/qdunit.cpp" -o "$p/qdunit.moc"
"$w/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit "${defs[@]}" "${inc[@]}" -DNDEBUG -O2 -std=c++17 -fPIC -fvisibility=hidden -fvisibility-inlines-hidden -Wall -Wextra -Werror -ffunction-sections -fdata-sections -c "$plugin/qdunit.cpp" -o "$p/qdunit.o"
"$DUNIT_LLVM_BIN/llvm-ar" rcsD "$p/libqdunit_readback.a" "$p/qdunit.o"
(cd "$p"; sha256sum -c <<'PIN'
c296b898122c4931fcf1beba97b1e13d441892650fc6474780a74e4b4024bfad  libqdunit_readback.a
PIN
)
