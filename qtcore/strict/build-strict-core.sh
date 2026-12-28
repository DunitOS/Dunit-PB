#!/bin/bash
# Fresh isolated strict static QtCore 6.12.1 migration. No reuse of frozen Qt objects.
set -euo pipefail
: "${CANDIDATE_DIR:?fresh absolute output root}" "${QTBASE_SRC:?pinned original QtBase source archive}" "${QT_HOST_PREFIX:?exact verified 120-file extended host prefix}" "${DUNIT_STRICT_OS_ROOT:?strict Dunit SDK checkout}" "${DUNIT_SYSROOT:?fresh strict static sysroot}" "${DUNIT_CXX_RUNTIME_ROOT:?new strict libcxx/libcxxabi/libunwind packages plus invariant generic builtins}" "${DUNIT_LLVM_BIN:?pinned LLVM23.1.5 tools}" "${CMAKE:?pinned cmake 3.31.6}" "${CMAKE_ABI_MODULES:?exact Modules directory}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
case "$CANDIDATE_DIR" in /*) ;; *) exit 2;; esac; [ ! -e "$CANDIDATE_DIR" ]
w="$CANDIDATE_DIR"; root=$(realpath "$DUNIT_STRICT_OS_ROOT"); sysroot=$(realpath "$DUNIT_SYSROOT"); packages=$(realpath "$DUNIT_CXX_RUNTIME_ROOT"); src=$(realpath "$QTBASE_SRC"); host=$(realpath "$QT_HOST_PREFIX"); export DUNIT_LLVM_BIN DUNIT_STRICT_OS_ROOT="$root"
printf '%s  %s\n' cd837bb9fd631e20439a04eaa0c2f252f19ad92fdf5adf10229d0fbc2fab2d53 "$src" 4c018503f82c25b84898206260c2347ff4b5e54f61a284d550953e2e30b3a138 "$sysroot/lib/libc.a" 8967c169b198c67bba96782b0bee12d33ebba0f07295588241ec98fea06a176c "$sysroot/include/dunit/abi_query.h" | sha256sum -c -
(cd "$here/.."; sha256sum --quiet -c "$here/proofs/base-patches.sha256")
(cd "$here/provenance"; sha256sum --quiet -c "$here/proofs/strict-source-pins.sha256")
for n in libcxx libcxxabi libunwind builtins; do cmp "$packages/$n/build.json" "$here/proofs/runtime-proof/$n.json"; done
python3 - "$here/proofs/host-manifest.json" "$host" <<'PY'
import hashlib,json,sys
from pathlib import Path
m=json.loads(Path(sys.argv[1]).read_text());root=Path(sys.argv[2]);assert len(m)==120
for e in m:
 if hashlib.sha256((root/e['path']).read_bytes()).hexdigest()!=e['sha256']:raise SystemExit('unqualified host file '+e['path'])
PY
mkdir -p "$w/source" "$w/build" "$w/host" "$w/runtime-packages" "$w/fixture"; tar -xJf "$src" --strip-components=1 -C "$w/source"; cp -a "$host" "$w/host/host-prefix"
for n in libcxx libcxxabi libunwind builtins; do cp -a "$packages/$n" "$w/runtime-packages/"; done
(cd "$w/source"; for p in "$here"/../patches/000{1,2,3,4}-*.patch; do patch -p1 < "$p"; done)
mkdir "$w/source/src/corelib/dunit"; cp "$sysroot/include/dunit/abi_query.h" "$w/source/src/corelib/dunit/abi_query.h"
python3 "$root/tools/sdk/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$sysroot" --source-root "$w/source" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$w/runtime-packages/libcxx" --libcxxabi-package "$w/runtime-packages/libcxxabi" --libunwind-package "$w/runtime-packages/libunwind" --builtins-package "$w/runtime-packages/builtins" --output "$w/profile"
python3 - "$here/proofs/runtime-inputs.json" "$w/profile/runtime.json" <<'PY'
import json,sys
from pathlib import Path
expected,actual=(json.loads(Path(x).read_text()) for x in sys.argv[1:]); paths={'sysroot','project_source','packages','cmake_abi_modules'}
assert {k:v for k,v in expected.items() if k not in paths}=={k:v for k,v in actual.items() if k not in paths},'unqualified strict runtime profile'
PY
cp "$here/configure-exact.sh" "$w/"; cp "$here/tests/"{qtcore_app.cpp,strict_main.cpp,build-witness.sh,dunit.toml,live.py,stage-app.sh} "$w/fixture/"
"$w/configure-exact.sh" > "$w/configure.log" 2>&1
mkdir -p "$w/build/src/corelib/Core_autogen/include" "$w/build/src/corelib/.rcc"
for feature in process concurrent gui widgets network; do grep -Fxq "QT_FEATURE_${feature}:INTERNAL=OFF" "$w/build/CMakeCache.txt"; done
ninja -C "$w/build" -j "${JOBS:-3}" Core > "$w/build.log" 2>&1
(cd "$w/build"; sha256sum -c "$here/proofs/artifacts.sha256")
"$w/fixture/build-witness.sh" > "$w/fixture/build.log" 2>&1
(cd "$w/fixture"; sha256sum -c "$here/proofs/witness.sha256")
printf '%s\n' 'Fresh strict static QtCore and ordinary witness matched all pinned binaries. Native acceptance must be run independently; no install performed.'
