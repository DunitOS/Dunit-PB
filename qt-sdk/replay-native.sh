#!/bin/bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${DUNIT_OS_ROOT:?strict native SDK source}" "${DUNIT_NATIVE_BASE:?qualified boot build}" "${DUNIT_TEMPLATE:?exact ordinary desktop test template}" "${DUNIT_QEMU_DATA:?firmware dir}"
[ "$#" -eq 3 ] || { echo "usage: replay-native.sh widgets|quick|contact|combined|combined-desktop|combined-data <exact ELF> <new isolated output root>" >&2; exit 2; }
mode=$1; elf=$(realpath "$2"); out=$(realpath -m "$3")
[[ "$mode" == widgets || "$mode" == quick || "$mode" == contact || "$mode" == combined || "$mode" == combined-desktop || "$mode" == combined-data ]]
[ ! -e "$out" ]; mkdir "$out"
receipt="$here/proofs/$mode-native.json"
python3 - "$receipt" "$elf" "$DUNIT_TEMPLATE" <<'PY'
import hashlib,json,sys
from pathlib import Path
r=json.load(open(sys.argv[1]));elf=Path(sys.argv[2]);template=Path(sys.argv[3])
for p,k in ((elf,"fixture_sha256"),(template/"iso/boot/kernel.elf","kernel_sha256"),(template/"overlay/app/gui_server","wm_sha256")):
 assert hashlib.sha256(p.read_bytes()).hexdigest()==r[k],p
PY
manifest="$here/$mode/dunit.toml"; live="$here/$mode/live.py"
if [ "$mode" = widgets ]; then manifest="$here/widgets/app.toml"; fi
if [ "$mode" = combined ]; then
  manifest="$here/../qtquick/combined/tests/dunit.toml"
  live="$here/../qtquick/combined/tests/live.py"
fi
bash "$here/tests/stage-app.sh" "$elf" "$manifest" "$out/stage"
# An independently staged ISO can have different recording metadata. Hash the
# actual ISO and verify unchanged bytes before the second lane.
sha256sum "$out/stage/test.iso" > "$out/staged-iso.sha256"
python3 "$live" "$out/stage/test.iso" "$out/default" --os "$DUNIT_OS_ROOT" --firmware "$DUNIT_QEMU_DATA"
sha256sum -c "$out/staged-iso.sha256"
python3 "$live" "$out/stage/test.iso" "$out/trusted" --os "$DUNIT_OS_ROOT" --firmware "$DUNIT_QEMU_DATA" --trusted
