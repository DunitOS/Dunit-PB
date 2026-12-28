#!/bin/bash
# New legitimate configure against a copied stock qualified Dunit QtBase source.
set -euo pipefail
: "${CANDIDATE_DIR:?qualified immutable QtGuiCandidate}" "${PROCESS_WORK:?new isolated directory}" "${DUNIT_CXX_SDK:?}" "${DUNIT_SYSROOT:?}" "${DUNIT_CXX_RUNTIME_ROOT:?}" "${DUNIT_LLVM_BIN:?}" "${CMAKE_ABI_MODULES:?}" "${CMAKE:?}"
here=$(cd "$(dirname "$0")" && pwd);c=$(realpath "$CANDIDATE_DIR");w=$(realpath -m "$PROCESS_WORK")
[ ! -e "$w" ] && [ "$("$CMAKE" --version | head -1)" = 'cmake version 3.31.6' ]
case "$w/" in "$c/"*) exit 2;; esac
(cd "$c/source";sha256sum --quiet -c "$here/recipe/upstream-source.sha256")
mkdir -p "$w/source"
cp -a "$c/source/." "$w/source/"
cp -a "$c/host" "$w/host"
(cd "$w/source";patch -p1 --fuzz=0 < "$here/recipe/native-qprocess.patch")
python3 "$DUNIT_CXX_SDK/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$DUNIT_SYSROOT" --source-root "$w/source" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$DUNIT_CXX_RUNTIME_ROOT/libcxx" --libcxxabi-package "$DUNIT_CXX_RUNTIME_ROOT/libcxxabi" --libunwind-package "$DUNIT_CXX_RUNTIME_ROOT/libunwind" --builtins-package "$DUNIT_CXX_RUNTIME_ROOT/builtins" --output "$w/profile"
python3 - "$here/recipe/runtime-inputs.json" "$w/profile/runtime.json" <<'PY_VERIFY'
import json,sys,pathlib
e=json.loads(pathlib.Path(sys.argv[1]).read_text());a=json.loads(pathlib.Path(sys.argv[2]).read_text())
assert all(a.get(k)==v for k,v in e.items()),"unqualified runtime"
PY_VERIFY
bash "$here/recipe/configure-exact.sh" "$w" "$w"
grep -q '^#define QT_FEATURE_process 1$' "$w/build/src/corelib/qtcore-config.h"
grep -q 'qprocess_dunit.cpp.o:' "$w/build/build.ninja"
! grep -q 'forkfd_qt.c.o:' "$w/build/build.ninja"
mkdir -p "$w/build/src/corelib/Core_autogen/include" "$w/build/src/corelib/.rcc"
ninja -C "$w/build" -j "${JOBS:-4}" Core
(cd "$w/build";sha256sum -c "$here/recipe/qualified-core.sha256")
