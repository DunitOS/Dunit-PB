#!/bin/bash
set -euo pipefail
: "${CANDIDATE_DIR:?qualified exact strict QtGui source/build}" "${COMBINED_WORK:?new isolated directory}" "${DUNIT_STRICT_OS_ROOT:?strict SDK source}" "${DUNIT_SYSROOT:?exact fresh strict static sysroot}" "${DUNIT_CXX_RUNTIME_ROOT:?new static runtime receipts + invariant builtins}" "${DUNIT_LLVM_BIN:?}" "${CMAKE_ABI_MODULES:?}" "${CMAKE:?}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd); c=$(realpath "$CANDIDATE_DIR"); w=$(realpath -m "$COMBINED_WORK"); pk=$(realpath "$DUNIT_CXX_RUNTIME_ROOT")
[ ! -e "$w" ]; case "$w/" in "$c/"*) exit 2;; esac
(cd "$c/build"; sha256sum -c "$here/../../qtwidgets/strict/proofs/core-artifacts.sha256"; sha256sum -c "$here/../../qtwidgets/strict/proofs/gui-artifacts.sha256"; sha256sum -c "$here/../../qtwidgets/strict/proofs/widgets-artifacts.sha256")
(cd "$c/source"; sha256sum -c "$here/../process-native/recipe/upstream-source.sha256")
[ "$(sha256sum "$here/../process-native/recipe/native-qprocess.patch"|cut -d' ' -f1)" = c4a9d0403d0c0c8e913ac16e246b78a8e1bb3fd85656ea6b1b143312c6b81598 ]
for n in libcxx libcxxabi libunwind builtins; do cmp "$pk/$n/build.json" "$here/../strict/proofs/runtime-proof/$n.json"; done
mkdir -p "$w/source" "$w/fixture" "$w/runtime-packages"; cp -a "$c/source/." "$w/source/"; cp -a "$c/host" "$w/host"
for n in libcxx libcxxabi libunwind builtins; do cp -a "$pk/$n" "$w/runtime-packages/"; done
(cd "$w/source"; patch -p1 --fuzz=0 < "$here/../process-native/recipe/native-qprocess.patch")
cp "$here/recipe/configure-exact.sh" "$w/"; cp "$here/tests/"* "$w/fixture/"
python3 "$DUNIT_STRICT_OS_ROOT/tools/sdk/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$DUNIT_SYSROOT" --source-root "$w/source" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$w/runtime-packages/libcxx" --libcxxabi-package "$w/runtime-packages/libcxxabi" --libunwind-package "$w/runtime-packages/libunwind" --builtins-package "$w/runtime-packages/builtins" --output "$w/profile"
python3 - "$here/proofs/runtime-inputs.json" "$w/profile/runtime.json" <<'PY_VERIFY'
import json,sys
from pathlib import Path
expected,actual=(json.loads(Path(x).read_text()) for x in sys.argv[1:]); paths={'sysroot','project_source','packages','cmake_abi_modules'}
assert {k:v for k,v in expected.items() if k not in paths}=={k:v for k,v in actual.items() if k not in paths},'unqualified strict runtime profile'
PY_VERIFY
bash "$w/configure-exact.sh" "$w" "$w" > "$w/configure.log" 2>&1
grep -Fxq 'QT_FEATURE_process:INTERNAL=ON' "$w/build/CMakeCache.txt"
grep -Fxq 'QT_FEATURE_concurrent:INTERNAL=ON' "$w/build/CMakeCache.txt"
mkdir -p "$w/build/src/corelib/Core_autogen/include" "$w/build/src/corelib/.rcc" "$w/build/src/concurrent/Concurrent_autogen/include"
ninja -C "$w/build" -j "${JOBS:-5}" Core Concurrent > "$w/build.log" 2>&1
(cd "$w/build"; sha256sum -c "$here/proofs/core-artifacts.sha256")
"$w/fixture/build-witnesses.sh" > "$w/fixture/build.log" 2>&1
(cd "$w/fixture"; sha256sum -c "$here/proofs/witness.sha256")
