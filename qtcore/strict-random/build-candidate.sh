#!/bin/bash
set -euo pipefail
: "${CANDIDATE_DIR:?qualified exact strict QtCore source/build}" "${RANDOM_WORK:?new isolated directory}" "${DUNIT_STRICT_OS_ROOT:?strict SDK source}" "${DUNIT_SYSROOT:?exact fresh strict static sysroot}" "${DUNIT_CXX_RUNTIME_ROOT:?new static runtime receipts + invariant builtins}" "${DUNIT_LLVM_BIN:?}" "${CMAKE_ABI_MODULES:?}" "${CMAKE:?}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd); c=$(realpath "$CANDIDATE_DIR"); w=$(realpath -m "$RANDOM_WORK"); pk=$(realpath "$DUNIT_CXX_RUNTIME_ROOT")
[ ! -e "$w" ]; case "$w/" in "$c/"*) exit 2;; esac
(cd "$c/build"; sha256sum -c "$here/../strict/proofs/artifacts.sha256")
[ "$(sha256sum "$c/source/src/corelib/global/qrandom.cpp"|cut -d' ' -f1)" = 1ce3a684da4a643a347ff4ee58e0f5f3301c60345a8ee11c831e94562669cfbc ]
[ "$(sha256sum "$here/recipe/0001-dunit-check-native-entropy.patch"|cut -d' ' -f1)" = 6423586cf05cd86a57f42f33a8289e848e06a1f63b40448ea1f70272ae8122f6 ]
for n in libcxx libcxxabi libunwind builtins; do cmp "$pk/$n/build.json" "$here/../strict/proofs/runtime-proof/$n.json"; done
mkdir -p "$w/source" "$w/fixture" "$w/runtime-packages"; cp -a "$c/source/." "$w/source/"; cp -a "$c/host" "$w/host"
for n in libcxx libcxxabi libunwind builtins; do cp -a "$pk/$n" "$w/runtime-packages/"; done
(cd "$w/source"; patch -p1 --fuzz=0 < "$here/recipe/0001-dunit-check-native-entropy.patch")
cp "$here/recipe/configure-exact.sh" "$w/"; cp "$here/tests/"* "$w/fixture/"
python3 "$DUNIT_STRICT_OS_ROOT/tools/sdk/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$DUNIT_SYSROOT" --source-root "$w/source" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$w/runtime-packages/libcxx" --libcxxabi-package "$w/runtime-packages/libcxxabi" --libunwind-package "$w/runtime-packages/libunwind" --builtins-package "$w/runtime-packages/builtins" --output "$w/profile"
python3 - "$here/proofs/runtime-inputs.json" "$w/profile/runtime.json" <<'PY_VERIFY'
import json,sys
from pathlib import Path
expected,actual=(json.loads(Path(x).read_text()) for x in sys.argv[1:]); paths={'sysroot','project_source','packages','cmake_abi_modules'}
assert {k:v for k,v in expected.items() if k not in paths}=={k:v for k,v in actual.items() if k not in paths},'unqualified strict runtime profile'
PY_VERIFY
"$w/configure-exact.sh" > "$w/configure.log" 2>&1
grep -Fxq 'QT_FEATURE_getentropy:INTERNAL=ON' "$w/build/CMakeCache.txt"
grep -Fxq 'QT_FEATURE_randomgenerator_disable_fallback:INTERNAL=ON' "$w/build/CMakeCache.txt"
mkdir -p "$w/build/src/corelib/Core_autogen/include" "$w/build/src/corelib/.rcc"
ninja -C "$w/build" -j "${JOBS:-5}" Core > "$w/build.log" 2>&1
(cd "$w/build"; sha256sum -c "$here/proofs/artifacts.sha256")
"$w/fixture/build-witness.sh" > "$w/fixture/build.log" 2>&1
(cd "$w/fixture"; sha256sum -c "$here/proofs/witness.sha256")
