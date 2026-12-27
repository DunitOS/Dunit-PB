#!/usr/bin/env python3
"""Exercise only ordinary DWM user input, with real QMP screenshots/IPC markers."""
from pathlib import Path
import argparse, os, re, sys, time, subprocess, json, hashlib
from PIL import Image

ap=argparse.ArgumentParser()
ap.add_argument("iso",type=Path)
ap.add_argument("out",type=Path)
ap.add_argument("--os",type=Path,required=True,help="DunitOS checkout containing tools/qemu_test.py")
ap.add_argument("--firmware",type=Path,required=True)
args=ap.parse_args()
sys.path.insert(0,str(args.os.resolve()/"tools"))
from qemu_test import Qmp,build_qemu_command

out=args.out.resolve();out.mkdir()
serial=out/"serial.log"
command=build_qemu_command(args.iso.resolve(),False,"tcg","1024",out/"qmp",serial,
    ["-L",str(args.firmware.resolve()),"-nic","none","-smp","2"],qmp_transport="stdio")
root_re=re.compile(r"\[QT-FILE\] root (-?\d+) (-?\d+) (\d+) (\d+)")
dialog_re=re.compile(r"\[QT-FILE\] dialog (-?\d+) (-?\d+) (\d+) (\d+) name=(-?\d+),(-?\d+) open=(-?\d+),(-?\d+)")
forbidden=("[QT-FILE] FAIL","[USER-FAULT]","[PANIC]","application failed:")

def read():
    s=serial.read_text(errors="replace") if serial.exists() else ""
    if any(n in s for n in forbidden):raise RuntimeError("guest reported failure; see serial.log")
    return s
def wait(marker,timeout=12,start=0):
    until=time.monotonic()+timeout
    while time.monotonic()<until:
        if marker in read()[start:]:return
        time.sleep(.1)
    raise RuntimeError(f"missing real marker {marker!r}")
def near(pixel,color,tol=22):
    return all(abs(a-b)<=tol for a,b in zip(pixel,color))
def shot(q,name):
    q.screendump(out/f"{name}.ppm")
    image=Image.open(out/f"{name}.ppm").convert("RGB")
    if image.size!=(1920,1080):raise RuntimeError(f"unexpected screen: {image.size}")
    image.save(out/f"{name}.png")
    return image
def close_point(image,rect):
    x,y,w,h=rect
    # A traffic-light close control must be visible and genuinely red.
    pts=[]
    for yy in range(max(0,y-32),min(image.height,y)):
        for xx in range(max(0,x),min(image.width,x+45)):
            r,g,b=image.getpixel((xx,yy))
            if r>=180 and g<=125 and b<=125 and r>1.45*g and r>1.45*b:
                pts.append((xx,yy))
    if len(pts)<8:raise RuntimeError("red close button not visible in authenticated title geometry")
    return (round(sum(x for x,y in pts)/len(pts)),round(sum(y for x,y in pts)/len(pts)))
def motion(q,dx,dy):
    while dx or dy:
        x=max(-100,min(100,dx));y=max(-100,min(100,dy))
        events=[{"type":"rel","data":{"axis":a,"value":v}} for a,v in [("x",x),("y",y)] if v]
        reply=q.execute("input-send-event",{"events":events})
        if "error" in reply:raise RuntimeError(reply)
        dx-=x;dy-=y;time.sleep(.04)
def move(q,x,y):
    # Relative PS/2 cursor bounded at the upper-left corner; no synthetic GUI event.
    motion(q,-2400,-2400)
    motion(q,x,y)
    time.sleep(.2)
def button(q,down):
    reply=q.execute("input-send-event",{"events":[{"type":"btn","data":{"button":"left","down":down}}]})
    if "error" in reply:raise RuntimeError(reply)
    time.sleep(.12)
def click(q,point):
    move(q,*point);button(q,True);button(q,False)
def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def last(pattern):
    until=time.monotonic()+15
    while time.monotonic()<until:
        matches=list(pattern.finditer(read()))
        if matches:return tuple(map(int,matches[-1].groups()))
        time.sleep(.1)
    raise RuntimeError("actual native Qt file dialog geometry unavailable")
with (out/"qemu-stderr.log").open("wb") as err:
    proc=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err);q=Qmp(out/"qmp",reader=proc.stdout,writer=proc.stdin)
    try:
        q.connect(); wait("[QT-FILE] native QtWidgets pid=",80)
        root=last(root_re);x,y,w,h=root;time.sleep(.7);before=shot(q,"parent")
        click(q,(x+130,y+56));wait("[QT-FILE] generated local file /tmp/qtpick")
        d=last(dialog_re);dx,dy,dw,dh,nx,ny,ox,oy=d
        time.sleep(1.0);dialog=shot(q,"file-dialog")
        crop=dialog.crop((dx,dy,dx+dw,dy+dh));base=before.crop((dx,dy,dx+dw,dy+dh))
        if sum(a!=b for a,b in zip(crop.getdata(),base.getdata()))<dw*dh//3:raise RuntimeError("actual QFileDialog did not visibly map")
        click(q,(dx+nx,dy+ny))
        for key in ["q","t","p","i","c","k"]:
            q.send_key([key]);time.sleep(.12)
        time.sleep(.7);shot(q,"typed-file")
        q.send_key(["ret"])
        wait("[QT-FILE] selected actual path=/tmp/qtpick exact bytes=",30)
        time.sleep(.7);parent=shot(q,"selected-parent")
        click(q,close_point(parent,root));wait("[QT-FILE] OK local generated file selected/read/removed")
        wait("[GUI-EXIT] app=qt_filedialog_witness kind=0 code=0")
        wait("gui_server: reaped client")
        time.sleep(.4);shot(q,"closed")
        receipt={"status":"PASS","iso_sha256":digest(args.iso.resolve()),"serial_sha256":digest(serial),
                 "root":root,"dialog":d,"generated_guest_path":"/tmp/qtpick",
                 "screenshots":{p.name:digest(p) for p in sorted(out.glob("*.png"))}}
        (out/"receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
        print("PASS genuine native Qt QFileDialog typed local file and exact guest data",flush=True)
    finally:
        q.quit()
        try:proc.wait(timeout=5)
        except subprocess.TimeoutExpired:proc.terminate();proc.wait()
