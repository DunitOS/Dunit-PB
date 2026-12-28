#!/bin/bash
# Fresh isolated strict static QtGui/Widgets 6.12.1 migration. No reuse of frozen Qt objects.
set -euo pipefail
: "${CANDIDATE_DIR:?fresh absolute output root}" "${DUNIT_BRIDGE_SRC:?exact pinned public d570 source archive}" "${CONSUMER_DIR:?fresh output outside candidate}" "${QTBASE_SRC:?pinned original QtBase source archive}" "${QT_HOST_PREFIX:?exact verified 120-file extended host prefix}" "${DUNIT_STRICT_OS_ROOT:?strict Dunit SDK checkout}" "${DUNIT_SYSROOT:?fresh strict static sysroot}" "${DUNIT_CXX_RUNTIME_ROOT:?new strict libcxx/libcxxabi/libunwind packages plus invariant generic builtins}" "${DUNIT_LLVM_BIN:?pinned LLVM23.1.5 tools}" "${CMAKE:?pinned cmake 3.31.6}" "${CMAKE_ABI_MODULES:?exact Modules directory}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
case "$CANDIDATE_DIR" in /*) ;; *) exit 2;; esac; [ ! -e "$CANDIDATE_DIR" ]
w="$CANDIDATE_DIR"; root=$(realpath "$DUNIT_STRICT_OS_ROOT"); sysroot=$(realpath "$DUNIT_SYSROOT"); packages=$(realpath "$DUNIT_CXX_RUNTIME_ROOT"); src=$(realpath "$QTBASE_SRC"); host=$(realpath "$QT_HOST_PREFIX"); export DUNIT_LLVM_BIN DUNIT_STRICT_OS_ROOT="$root"
printf '%s  %s\n' cd837bb9fd631e20439a04eaa0c2f252f19ad92fdf5adf10229d0fbc2fab2d53 "$src" 4c018503f82c25b84898206260c2347ff4b5e54f61a284d550953e2e30b3a138 "$sysroot/lib/libc.a" 8967c169b198c67bba96782b0bee12d33ebba0f07295588241ec98fea06a176c "$sysroot/include/dunit/abi_query.h" | sha256sum -c -
(cd "$here/../.."; sha256sum --quiet -c "$here/proofs/base-patches.sha256")
(cd "$here/../../qtcore/strict/provenance"; sha256sum --quiet -c "$here/proofs/strict-prerequisite-source.sha256")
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
(cd "$w/source"; for p in "$here"/../../qtcore/patches/000{1,2,3,4}-*.patch "$here"/../../qtgui/patches/0005-*.patch "$here"/../patches/0006-*.patch; do patch -p1 < "$p"; done)
mkdir "$w/source/src/corelib/dunit"; cp "$sysroot/include/dunit/abi_query.h" "$w/source/src/corelib/dunit/abi_query.h"
python3 "$root/tools/sdk/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$sysroot" --source-root "$w/source" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$w/runtime-packages/libcxx" --libcxxabi-package "$w/runtime-packages/libcxxabi" --libunwind-package "$w/runtime-packages/libunwind" --builtins-package "$w/runtime-packages/builtins" --output "$w/profile"
python3 - "$here/proofs/strict-runtime-inputs.json" "$w/profile/runtime.json" <<'PY'
import json,sys
from pathlib import Path
expected,actual=(json.loads(Path(x).read_text()) for x in sys.argv[1:]); paths={'sysroot','project_source','packages','cmake_abi_modules'}
assert {k:v for k,v in expected.items() if k not in paths}=={k:v for k,v in actual.items() if k not in paths},'unqualified strict runtime profile'
PY
cp "$here/configure-exact.sh" "$w/"
"$w/configure-exact.sh" > "$w/configure.log" 2>&1
mkdir -p "$w/build/src/corelib/Core_autogen/include" "$w/build/src/corelib/.rcc" "$w/build/src/gui/Gui_autogen/include" "$w/build/src/gui/.rcc" "$w/build/src/widgets/Widgets_autogen/include" "$w/build/src/widgets/.rcc"
for feature in process concurrent network; do grep -Fxq "QT_FEATURE_${feature}:INTERNAL=OFF" "$w/build/CMakeCache.txt"; done
for feature in gui widgets; do grep -Fxq "QT_FEATURE_${feature}:INTERNAL=ON" "$w/build/CMakeCache.txt"; done
ninja -C "$w/build" -j "${JOBS:-3}" Core > "$w/core-build.log" 2>&1
(cd "$w/build"; sha256sum -c "$here/proofs/core-artifacts.sha256")
ninja -C "$w/build" -j "${JOBS:-3}" Gui Gui_resources_1 Gui_resources_2 > "$w/gui-build.log" 2>&1
(cd "$w/build"; sha256sum -c "$here/proofs/core-artifacts.sha256"; sha256sum -c "$here/proofs/gui-artifacts.sha256")
ninja -C "$w/build" -j "${JOBS:-3}" Widgets Widgets_resources_1 Widgets_resources_2 Widgets_resources_3 Widgets_resources_4 > "$w/widgets-build.log" 2>&1
(cd "$w/build"; sha256sum -c "$here/proofs/core-artifacts.sha256"; sha256sum -c "$here/proofs/gui-artifacts.sha256"; sha256sum -c "$here/proofs/widgets-artifacts.sha256")
cp -a "$here/qpa-strict" "$here/bridge-strict" "$w/"
"$w/qpa-strict/build.sh" > "$w/qpa-strict/build.log" 2>&1
printf '%s  %s\n' e707cddba3774d03bfab03543a4d755e676d842852617a8c26ca750c8aa93ba1 "$DUNIT_BRIDGE_SRC" | sha256sum -c -
mkdir "$w/bridge-strict/snapshot"
archive_prefix=dunit-os-d570521eab28c8109678738f56878054e30bb439
for n in runtime userspace abi protocols images; do tar xf "$DUNIT_BRIDGE_SRC" --strip-components=1 -C "$w/bridge-strict/snapshot" "$archive_prefix/$n"; done
(cd "$w/bridge-strict/snapshot"; sha256sum --quiet -c ../snapshot-files.sha256)
(cd "$w/bridge-strict"; cargo fetch --locked --target snapshot/userspace/x86_64-unknown-none.json -Z json-target-spec -Z build-std=core,alloc -Z build-std-features=compiler-builtins-mem)
"$w/bridge-strict/build.sh" > "$w/bridge-strict/build.log" 2>&1
(cd "$w"; sha256sum -c "$here/proofs/qpa-strict-artifacts.sha256")
export CANDIDATE_DIR="$w" DUNIT_CXX_SDK="$root/tools/sdk" DUNIT_CXX_RUNTIME_ROOT="$w/runtime-packages" READBACK_PLUGIN="$w/qpa-strict/libqdunit_readback.a" CLIPBOARD_BRIDGE="$w/bridge-strict/out/libdunit_qpa_private.a"
"$here/consumer/prepare.sh" "$here/consumer/sample" "$CONSUMER_DIR"
"$CMAKE" -S "$CONSUMER_DIR/src" -B "$CONSUMER_DIR" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$CONSUMER_DIR/toolchain.cmake" -DDUNIT_QT_CANDIDATE="$w"
"$CMAKE" --build "$CONSUMER_DIR" -j "${JOBS:-3}"
python3 "$root/tools/check_userspace_elf.py" "$CONSUMER_DIR/qt_consumer"
printf '%s  %s\n' e7235dc1a0f05c161cb544370d1e5a6ec98866741660ca7ff9728cf06adec63a "$CONSUMER_DIR/qt_consumer" | sha256sum -c -
printf '%s\n' 'Fresh strict static GUI/Widgets and ordinary witness matched all pinned binaries. Native acceptance must be run independently; no install performed.'
