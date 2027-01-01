#!/bin/sh
set -eu
export CC="${DUNIT_BACKEND_CC:?native-cc with pinned target compiler-rt}"
exec "${DUNIT_SYSROOT:?}/bin/dunit-cc" "$@"
