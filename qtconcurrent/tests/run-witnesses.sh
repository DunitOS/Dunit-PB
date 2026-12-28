#!/bin/bash
set -euo pipefail
root=$(realpath "$1"); w=$(realpath "$2"); source "$root/QtHostTools/env.sh"
export DUNIT_OS_ROOT="$root/NativeStage3/wm/OS" DUNIT_NATIVE_BASE="$root/NativeStage3/base/OS" DUNIT_TEMPLATE="$root/NativeStage3/recovered-template"
"$root/NativeStage3/stage-app.sh" "$w/fixture/qt_concurrent_fixture" "$w/fixture/concurrent.toml" "$w/stage-concurrent"
python3 "$w/fixture/live.py" "$DUNIT_OS_ROOT" "$w/stage-concurrent/test.iso" "$w/run-concurrent" "$DUNIT_QEMU_DATA" concurrent
"$root/NativeStage3/stage-app.sh" "$w/fixture/qtcore_app" "$w/fixture/core.toml" "$w/stage-core"
python3 "$w/fixture/live.py" "$DUNIT_OS_ROOT" "$w/stage-core/test.iso" "$w/run-core" "$DUNIT_QEMU_DATA" core
