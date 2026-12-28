#!/bin/bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${DUNIT_OS_ROOT:?strict native SDK source}" "${DUNIT_QEMU_DATA:?host firmware directory}"
[ "$#" -eq 3 ]; iso=$(realpath "$1"); out=$(realpath -m "$2"); lane=$3
[[ "$lane" == default || "$lane" == trusted ]] && [ ! -e "$out" ]
printf '%s  %s\n' 09a6d6239ea8d61a55d99a87f846a726d708d48a7c69e70e525846fb5954eef0 "$here/host-modules.txt" | sha256sum -c -
flags=(); [ "$lane" != trusted ] || flags+=(--trusted)
python3 "$here/interactive.py" "$iso" "$out" --os "$DUNIT_OS_ROOT" --firmware "$DUNIT_QEMU_DATA" "${flags[@]}" &
p=$!
for i in $(seq 1 100); do [ ! -d "$out" ] || break; sleep .1; done
cp "$here"/command-*.json "$out/"
wait "$p"
python3 "$here/verify-modules.py" "$out" "$here/host-modules.txt"
