#!/bin/bash
# New legitimate QtBase configure; never force-undef a disabled feature.
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${CANDIDATE_DIR:?existing fully qualified immutable QtGuiCandidate source/profile}"
: "${CONCURRENT_WORK:?new isolated build destination}"
: "${CMAKE:?matching approved CMake 3.31.6}"
c=$(realpath "$CANDIDATE_DIR"); w=$(realpath -m "$CONCURRENT_WORK")
[ ! -e "$w" ] && [ "$("$CMAKE" --version | head -1)" = 'cmake version 3.31.6' ]
(cd "$c/build" && sha256sum -c "$here/recipe/base-equivalence.sha256")
(cd "$c/source" && sha256sum -c "$here/recipe/upstream-concurrent-source.sha256")
python3 - "$here/recipe/runtime-inputs.json" "$c/profile/runtime.json" <<'PY2'
import json,sys,pathlib
e=json.loads(pathlib.Path(sys.argv[1]).read_text());a=json.loads(pathlib.Path(sys.argv[2]).read_text())
assert all(a.get(k)==v for k,v in e.items()),'unqualified runtime'
PY2
mkdir -p "$w/build"
bash "$here/recipe/configure-exact.sh" "$c" "$w"
grep -q '^#define QT_FEATURE_concurrent 1$' "$w/build/src/corelib/global/qconfig.h"
! grep -q '^#define QT_NO_CONCURRENT' "$w/build/src/corelib/global/qconfig.h"
cmp "$c/build/src/corelib/qtcore-config.h" "$w/build/src/corelib/qtcore-config.h"
cmp "$c/build/src/corelib/qtcore-config_p.h" "$w/build/src/corelib/qtcore-config_p.h"
mkdir -p "$w/build/src/corelib/Core_autogen/include" "$w/build/src/corelib/.rcc" "$w/build/src/concurrent/Concurrent_autogen/include"
ninja -C "$w/build" -j "${JOBS:-4}" Concurrent
(cd "$w/build" && sha256sum -c "$here/recipe/base-equivalence.sha256")
(cd "$c/build" && sha256sum -c "$here/recipe/base-equivalence.sha256")
sha256sum "$w/build/lib/libQt6Concurrent.a"
printf '%s\n' 'Experimental native x86 static candidate; native fixtures and exact runtime requalification required for successors.'
