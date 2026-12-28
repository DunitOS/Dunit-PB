#!/bin/bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${CANDIDATE_DIR:?fresh strict GUI}" "${PRINT_WORK:?fresh module directory}" "${DUNIT_SYSROOT:?exact strict native sysroot}"
printf '%s  %s\n' 4c018503f82c25b84898206260c2347ff4b5e54f61a284d550953e2e30b3a138 "$DUNIT_SYSROOT/lib/libc.a" | sha256sum -c -
(cd "$CANDIDATE_DIR/build"; sha256sum -c "$here/../../qtquick/strict/proofs/base-artifacts.sha256")
bash "$here/../build-candidate.sh"
(cd "${PRINT_WORK}/build"; sha256sum -c "$here/module-artifacts.sha256")
(cd "$CANDIDATE_DIR/build"; sha256sum -c "$here/../../qtquick/strict/proofs/base-artifacts.sha256")
