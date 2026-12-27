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
colors={"S":(225,82,44),"R":(25,143,188)}
root_re=re.compile(r"\[QT-CLIP\] root ([SR]) (-?\d+) (-?\d+) (\d+) (\d+)")
pid_re=re.compile(r"\[QT-CLIP\] native QtWidgets side=([SR]) pid=(\d+)")
forbidden=("[QT-CLIP] FAIL","[USER-FAULT]","[PANIC]","application failed:")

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
def visible_point(image,name,rect):
    x,y,w,h=rect
    # Prefer body pixels away from the border and the event badges.
    for yy in range(max(0,y+60),min(image.height,y+h-12),12):
        for xx in range(max(0,x+12),min(image.width,x+w-12),12):
            if all(near(image.getpixel((xx+dx,yy+dy)),colors[name]) for dx,dy in [(0,0),(-3,0),(3,0),(0,-3),(0,3)]):
                return (xx,yy)
    raise RuntimeError(f"{name} has no visible selectable body")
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
def last(name):
    until=time.monotonic()+15
    while time.monotonic()<until:
        matches=[tuple(map(int,m.groups()[1:])) for m in root_re.finditer(read()) if m.group(1)==name]
        if matches:return matches[-1]
        time.sleep(.1)
    raise RuntimeError("actual native Qt clipboard surface geometry unavailable")
def focus_line(q,name,img,rect):
    click(q,visible_point(img,name,rect))
    x,y,w,h=rect
    click(q,(x+160,y+56))
    time.sleep(.4)

with (out/"qemu-stderr.log").open("wb") as err:
    proc=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err);q=Qmp(out/"qmp",reader=proc.stdout,writer=proc.stdin)
    try:
        q.connect(); wait("[QT-CLIP] native QtWidgets side=S pid=",80);wait("[QT-CLIP] native QtWidgets side=R pid=",80)
        s,r=last("S"),last("R")
        pids={side:int(pid) for side,pid in pid_re.findall(read())}
        if len(pids)!=2 or pids["S"]==pids["R"]:raise RuntimeError("not distinct native processes")
        time.sleep(.7);both=shot(q,"both")
        focus_line(q,"S",both,s);q.send_key(["ctrl","a"]);time.sleep(.2);q.send_key(["ctrl","c"])
        wait("[QT-CLIP] sender acknowledged clipboard change");wait("[QT-CLIP] copy shortcut sender")
        time.sleep(.4);copied=shot(q,"sender-copied")
        focus_line(q,"R",copied,r);q.send_key(["ctrl","v"]);wait("[QT-CLIP] receiver paste exact=1 empty=0")
        time.sleep(.6);received=shot(q,"receiver-pasted")
        click(q,visible_point(received,"S",s));time.sleep(.4);raised=shot(q,"sender-raised")
        click(q,close_point(raised,s));wait("[QT-CLIP] OK side=S")
        wait("[GUI-EXIT] app=qt_clipboard_sender kind=0 code=0");wait(f"gui_server: reaped client pid={pids['S']}")
        time.sleep(.5);one=shot(q,"receiver-survives")
        focus_line(q,"R",one,r);q.send_key(["ctrl","a"]);q.send_key(["backspace"]);time.sleep(.3);q.send_key(["ctrl","v"])
        wait("[QT-CLIP] receiver paste exact=0 empty=1")
        time.sleep(.5);cleared=shot(q,"owner-disconnect-cleared")
        click(q,close_point(cleared,r));wait("[QT-CLIP] OK side=R")
        wait("[GUI-EXIT] app=qt_clipboard_receiver kind=0 code=0");wait(f"gui_server: reaped client pid={pids['R']}")
        time.sleep(.4);shot(q,"closed")
        receipt={"status":"PASS","iso_sha256":digest(args.iso.resolve()),"serial_sha256":digest(serial),
                 "distinct_pids":pids,"sender":s,"receiver":r,
                 "screenshots":{p.name:digest(p) for p in sorted(out.glob("*.png"))}}
        (out/"receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
        print("PASS genuine two-process Qt scoped text clipboard and owner disconnect clear",flush=True)
    finally:
        q.quit()
        try:proc.wait(timeout=5)
        except subprocess.TimeoutExpired:proc.terminate();proc.wait()
