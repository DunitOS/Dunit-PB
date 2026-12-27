#!/usr/bin/env bash
# Real mouse input; screenshots and canvas witness. Host tools only.
set -euo pipefail
: "${DUNIT_OS_ROOT:?DunitOS SDK checkout}"
: "${DUNIT_QEMU_DATA:?QEMU firmware data path}"
[ "$#" -eq 2 ]
iso=$(realpath "$1")
out=$(realpath -m "$2")
[ ! -e "$out" ]
mkdir "$out"
python3 - "$out" "${XAOS_TEST_CLOSE:-1}" <<'PY'
import json,sys
from pathlib import Path
p=Path(sys.argv[1])
def move(x,y,n): return {"relative_motion":{"x":x,"y":y,"repeat":n,"interval":0.04}}
def shot(name): return {"execute":"screendump","arguments":{"filename":str(p/f"{name}.ppm")}}
def delay(ms): return {"delay_ms":ms}
def button(d): return {"execute":"input-send-event","arguments":{"events":[{"type":"btn","data":{"down":d,"button":"left"}}]}}
a=[{"wait_marker":"[GUI-PRESENT] app=xaos","timeout":50},delay(3000), shot("before"),move(-127,-127,18),move(127,0,6),move(0,127,3),move(30,40,1),delay(300),button(True),delay(1800),button(False),delay(2000),shot("zoom"),delay(500)]
required=["[GUI-PRESENT] app=xaos"]
if sys.argv[2]=="1":
   a += [move(-127,-127,18),move(127,0,2),move(64,116,1),delay(250),button(True),delay(100),button(False),{"wait_marker":"[GUI-EXIT] app=xaos kind=0 code=0","timeout":20},{"wait_marker":"gui_server: reaped client","timeout":15},delay(400),shot("closed")]
   required += ["[GUI-EXIT] app=xaos kind=0 code=0","gui_server: reaped client"]
json.dump({"description":"Native XaoS real pointer zoom and optional close diagnostic","run":{"actions":a},"required":required,"forbidden":["[USER-FAULT]","[PANIC]","Dunit QPA: only one native raster top-level per process is qualified","Dunit QPA: native operation failed"]},open(p/"markers.json","w"),indent=2)
PY
python3 "$DUNIT_OS_ROOT/tools/qemu_test.py" --iso "$iso" --accel tcg --cpus 2 --mem 1024 --qmp-transport stdio --workdir "$out/run" \
    --qemu-arg=-L --qemu-arg="$DUNIT_QEMU_DATA" --qemu-arg=-nic --qemu-arg=none \
    --ready-marker 'gui_server: desktop ready' --markers-file "$out/markers.json"
python3 - "$out" <<'PY'
from PIL import Image,ImageChops
from pathlib import Path
import sys
p=Path(sys.argv[1])
names=("before","zoom","closed") if (p/"closed.ppm").exists() else ("before","zoom")
images=[Image.open(p/f"{name}.ppm").convert("RGB") for name in names]
before,zoom=images[:2]
for name,im in zip(names,images):
    assert im.size==(1920,1080)
    im.save(p/f"{name}.png")
box=(320,190,1080,710)
a,b=before.crop(box),zoom.crop(box)
changed=sum(x!=y for x,y in zip(a.getdata(),b.getdata()))
assert changed>=100000,(changed,"native zoom did not visibly change canvas")
print("Changed canvas pixels:",changed,"/",a.width*a.height)
PY
sha256sum "$out"/*.png "$out/run/qemu-serial.full.log"
