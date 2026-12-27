#!/usr/bin/env python3
"""Offline native XaoS About witness with actual physical-input QMP events."""
from pathlib import Path
import argparse, hashlib, json, re, subprocess, sys, time
from PIL import Image

parser = argparse.ArgumentParser()
parser.add_argument("iso", type=Path)
parser.add_argument("out", type=Path)
parser.add_argument("--os", required=True, type=Path)
parser.add_argument("--firmware", required=True, type=Path)
args = parser.parse_args()
sys.path.insert(0, str(args.os.resolve() / "tools"))
from qemu_test import Qmp, build_qemu_command

out = args.out.resolve()
out.mkdir()
serial = out / "serial.log"
command = build_qemu_command(args.iso.resolve(), False, "tcg", "1024", out / "qmp", serial,
                             ["-L", str(args.firmware.resolve()), "-nic", "none", "-smp", "2"], qmp_transport="stdio")
actions = json.loads((Path(__file__).parent / "modal-actions.json").read_text())

def read_serial():
    text = serial.read_text(errors="replace") if serial.exists() else ""
    if "[USER-FAULT]" in text or "[PANIC]" in text:
        raise RuntimeError("guest fault")
    return text

def wait_for(marker, timeout):
    until = time.monotonic() + timeout
    while time.monotonic() < until:
        if marker in read_serial():
            return
        time.sleep(.2)
    raise RuntimeError("missing marker: " + marker)

with (out / "qemu-stderr.log").open("wb") as err:
    proc = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=err)
    q = Qmp(out / "qmp", reader=proc.stdout, writer=proc.stdin)
    try:
        q.connect()
        wait_for("gui_server: desktop ready", 80)
        wait_for("[GUI-PRESENT] app=xaos", 50)
        time.sleep(2)
        q.screendump(out / "before.ppm")
        for action in actions:
            if "screenshot" in action:
                q.screendump(out / action["screenshot"])
            elif "delay" in action:
                time.sleep(float(action["delay"]))
            elif "motion" in action:
                dx, dy = action["motion"]
                while dx or dy:
                    x, y = max(-100, min(100, dx)), max(-100, min(100, dy))
                    events = [{"type": "rel", "data": {"axis": axis, "value": value}}
                              for axis, value in (("x", x), ("y", y)) if value]
                    result = q.execute("input-send-event", {"events": events})
                    if "error" in result:
                        raise RuntimeError(result)
                    dx -= x
                    dy -= y
                    time.sleep(.08)
            elif "button" in action:
                result = q.execute("input-send-event", {"events": [{"type": "btn", "data": {"button": "left", "down": action["button"]}}]})
                if "error" in result:
                    raise RuntimeError(result)
                time.sleep(.12)
            else:
                raise ValueError(action)
        wait_for("[GUI-EXIT] app=xaos kind=0 code=0", 20)
        wait_for("gui_server: reaped client", 15)
    finally:
        q.quit()
        try:
            proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proc.terminate()
            proc.wait()

text = read_serial()
root = re.search(r"created qt=(\d+) native=(\d+) parent=0 role=0", text)
modal = re.findall(r"created qt=(\d+) native=(\d+) parent=(\d+) role=4", text)
assert root and len(modal) == 2, (root, modal)
assert all(parent == root[2] for _, _, parent in modal)
assert len({native for _, native, _ in modal} | {root[2]}) == 3
assert len({qt for qt, _, _ in modal} | {root[1]}) == 3
images = {}
for name in ("before", "help-menu", "about", "blocked-canvas", "blocked-close", "about-reopen", "accepted", "zoom-after-modal", "closed"):
    im = Image.open(out / (name + ".ppm")).convert("RGB")
    assert im.size == (1920, 1080), im.size
    im.save(out / (name + ".png"))
    images[name] = im

def changed(a, b, box):
    return sum(x != y for x, y in zip(images[a].crop(box).getdata(), images[b].crop(box).getdata()))

# Dialog visibly occupies this known native desktop placement. Parent canvas
# crops exclude the dialog itself and both real pointer positions.
dialog = (440, 120, 940, 636)
canvas = (320, 190, 1080, 710)
blocked_crops = ((950, 170, 1080, 490), (950, 555, 1080, 710))
assert changed("before", "about", dialog) > 100000
assert changed("about", "blocked-canvas", dialog) < 2000
assert changed("about", "blocked-close", dialog) > 100000
assert changed("blocked-close", "about-reopen", dialog) > 100000
assert changed("about-reopen", "accepted", dialog) > 100000
assert changed("accepted", "blocked-close", canvas) < 2000
blocked = [changed("about", "blocked-canvas", crop) for crop in blocked_crops]
assert blocked == [0, 0], blocked
zoom = changed("accepted", "zoom-after-modal", canvas)
assert zoom >= 100000, zoom
assert changed("zoom-after-modal", "closed", canvas) >= 100000
receipt = {"status": "PASS", "modal_creates": modal, "blocked_canvas_changes": blocked,
           "zoom_after_modal_changed_pixels": zoom, "zoom_crop_pixels": 395200,
           "serial_sha256": hashlib.sha256(serial.read_bytes()).hexdigest(),
           "screenshot_sha256": {name: hashlib.sha256((out / (name + '.png')).read_bytes()).hexdigest() for name in images}}
(out / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n")
print(json.dumps(receipt, indent=2))
