#!/usr/bin/env bash
set -euo pipefail
: "${CANDIDATE_DIR:?qualified exact QtWidgets build tree}" "${DUNIT_CXX_SDK:?qualified existing Dunit SDK tools}" "${DUNIT_SYSROOT:?qualified SDK sysroot}" "${DUNIT_CXX_RUNTIME_ROOT:?qualified static C++ runtime packages}" "${DUNIT_LLVM_BIN:?qualified LLVM tools}" "${CMAKE_ABI_MODULES:?pinned CMake ABI input directory}" "${READBACK_PLUGIN:?qualified native QPA archive}" "${CLIPBOARD_BRIDGE:?qualified native QPA sealed bridge}"
[ "$#" -eq 2 ] || { echo "prepare.sh <consumer-source-dir> <new-build-dir>" >&2; exit 2; }
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
c=$(realpath "$CANDIDATE_DIR"); src=$(realpath "$1"); out=$(realpath -m "$2")
[ -d "$src" ] && [ -f "$src/CMakeLists.txt" ] && [ ! -e "$out" ]
case "$out/" in "$c/"*|"$src/"*) echo 'consumer build must be outside frozen Qt and input app source' >&2; exit 2;; esac
[ -z "$(find "$src" ! -type d ! -type f -print -quit)" ]
[ "$(sha256sum "$READBACK_PLUGIN" |cut -d' ' -f1)" = c296b898122c4931fcf1beba97b1e13d441892650fc6474780a74e4b4024bfad ]
[ "$(sha256sum "$CLIPBOARD_BRIDGE" |cut -d' ' -f1)" = 72440cc9b7e23e23ac7d6e5d51ea56482b4f70d639ddf6cb1c00076b585b946a ]
(cd "$DUNIT_CXX_SDK"; sha256sum -c <<'PIN'
0c6e3b0feef832942be0f133a159b572367c847f5658e966765ce65abaaa29dd  dunit_cxx_runtime_project.py
6473b93ffbb8d126e9b37306c4d513a6e7ad46fd456f3812c219439f33c0bab5  dunit_cxx_runtime_shared.py
c4f9830a5ba66ad6ea6b7111004a553496573c7fa7b916841f1cd894ff3425fc  dunit_cxx_runtime.py
67a30f9ed9498a6b4ec0f6370e43c1aa826fc4df0cf007bdc079da8169452a8f  dunit_cxx.py
PIN
)
mkdir -p "$out/pinned"
cp -a "$src" "$out/src"
cp "$READBACK_PLUGIN" "$out/pinned/libqdunit_readback.a"
cp "$CLIPBOARD_BRIDGE" "$out/pinned/libdunit_qpa_private.a"
cp "$here/import.cpp" "$out/pinned/"
cp "$here/"{toolchain.cmake,DunitQtPlatform.cmake} "$out/"
python3 "$DUNIT_CXX_SDK/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$DUNIT_SYSROOT" --source-root "$c" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$DUNIT_CXX_RUNTIME_ROOT/libcxx" --libcxxabi-package "$DUNIT_CXX_RUNTIME_ROOT/libcxxabi" --libunwind-package "$DUNIT_CXX_RUNTIME_ROOT/libunwind" --builtins-package "$DUNIT_CXX_RUNTIME_ROOT/builtins" --output "$out/profile"
python3 - "$here/runtime-inputs.json" "$out/profile/runtime.json" <<'PY_VERIFY'
import json,sys
from pathlib import Path
expected,actual=(json.loads(Path(arg).read_text()) for arg in sys.argv[1:])
for key,value in expected.items():
    if actual.get(key)!=value:raise SystemExit("Generated native runtime fingerprint mismatch: "+key)
PY_VERIFY
echo "Prepared $out: configure with -S $out/src -B $out -DCMAKE_TOOLCHAIN_FILE=$out/toolchain.cmake -DDUNIT_QT_CANDIDATE=$c"
