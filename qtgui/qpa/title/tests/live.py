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
colors={"A":(224,80,48),"B":(25,143,188)}
geometry_pattern=re.compile(r"\[QT-TITLE\] geometry ([AB]) id=(\d+) (-?\d+) (-?\d+) (\d+) (\d+)")
forbidden=("[QT-TITLE] FAIL","[USER-FAULT]","[PANIC]","application failed:")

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
def geometry(name):
    matches=[tuple(map(int,m.groups()[1:])) for m in geometry_pattern.finditer(read()) if m.group(1)==name]
    if not matches:raise RuntimeError(f"no real mapped geometry for {name}")
    id,x,y,w,h=matches[-1]
    return (x,y,w,h)
def stable(name,old=None):
    until=time.monotonic()+15
    while time.monotonic()<until:
        try:
            g=geometry(name)
            if old is None or g[2:]!=old[2:]:return g
        except RuntimeError:
            pass
        time.sleep(.1)
    raise RuntimeError(f"no mapped/changed geometry for {name}")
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
def title_crop(img,rect):
    x,y,w,h=rect
    return img.crop((x+65,y-32,x+w-12,y-2))
def changed(a,b):return sum(u!=v for u,v in zip(a.getdata(),b.getdata()))
def choose(q,name,img,rect):
    point=visible_point(img,name,rect)
    offset=len(read());click(q,point);wait("[QT-TITLE] click "+name,start=offset)
with (out/"qemu-stderr.log").open("wb") as err:
    proc=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err);q=Qmp(out/"qmp",reader=proc.stdout,writer=proc.stdin)
    try:
        q.connect(); wait("[QT-TITLE] native Qt pid=",80)
        a,b=stable("A"),stable("B")
        time.sleep(.8);both=shot(q,"both")
        choose(q,"B",both,b);time.sleep(.4);b0=shot(q,"B-initial")
        choose(q,"A",b0,a);time.sleep(.4);a0=shot(q,"A-initial")
        q.send_key(["t"]);wait("[QT-TITLE] requested A revised title")
        time.sleep(.7);a1=shot(q,"A-revised")
        ac0,ac1=title_crop(a0,a),title_crop(a1,a)
        ac0.save(out/"A-title-initial.png");ac1.save(out/"A-title-revised.png")
        count=changed(ac0,ac1)
        if count<30:raise RuntimeError("actual title chrome did not change")
        if changed(a0.crop((a[0]+50,a[1]+50,a[0]+a[2]-10,a[1]+a[3]-10)),a1.crop((a[0]+50,a[1]+50,a[0]+a[2]-10,a[1]+a[3]-10)))>100:raise RuntimeError("content changed unexpectedly on title update")
        choose(q,"B",a1,b);time.sleep(.4);b1=shot(q,"B-after-A-change")
        bc0,bc1=title_crop(b0,b),title_crop(b1,b)
        bc0.save(out/"B-title-initial.png");bc1.save(out/"B-title-after.png")
        sibling=changed(bc0,bc1)
        if sibling>10:raise RuntimeError("sibling title chrome changed")
        choose(q,"A",b1,a);time.sleep(.4);raised=shot(q,"A-raised")
        click(q,close_point(raised,a));time.sleep(.5);one=shot(q,"B-survives")
        click(q,close_point(one,b))
        wait("[QT-TITLE] OK scoped title update and sibling survival")
        if read().count("[QT-TITLE] OK scoped title update and sibling survival")!=1:raise RuntimeError("duplicate or missing close lifecycle marker")
        wait("[GUI-EXIT] app=multi_surface_witness kind=0 code=0")
        wait("gui_server: reaped client")
        time.sleep(.4);shot(q,"closed")
        receipt={"status":"PASS","iso_sha256":digest(args.iso.resolve()),"serial_sha256":digest(serial),
                 "A_geometry":a,"B_geometry":b,"A_title_changed_pixels":count,"B_title_changed_pixels":sibling,
                 "screenshots":{p.name:digest(p) for p in sorted(out.glob("*.png"))}}
        (out/"receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
        print("PASS real Qt scoped title chrome update and sibling unchanged",flush=True)
    finally:
        q.quit()
        try:proc.wait(timeout=5)
        except subprocess.TimeoutExpired:proc.terminate();proc.wait()
