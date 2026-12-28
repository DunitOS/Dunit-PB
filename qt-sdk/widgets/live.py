#!/usr/bin/env python3
"""Exercise only ordinary DWM user input, with real QMP screenshots/IPC markers."""
from pathlib import Path
import argparse, re, sys, time, subprocess, json, hashlib
from PIL import Image,ImageChops
ap=argparse.ArgumentParser()
ap.add_argument("iso",type=Path);ap.add_argument("out",type=Path)
ap.add_argument("--os",type=Path,required=True);ap.add_argument("--firmware",type=Path,required=True);ap.add_argument("--trusted",action="store_true")
args=ap.parse_args();sys.path.insert(0,str(args.os.resolve()/"tools"))
from qemu_test import Qmp,build_qemu_command,trusted_entropy_arguments
out=args.out.resolve();out.mkdir();serial=out/"serial.log"
extra=["-L",str(args.firmware.resolve()),"-nic","none","-smp","2"];extra=trusted_entropy_arguments(extra,"x86_64") if args.trusted else extra
command=build_qemu_command(args.iso.resolve(),False,"tcg","1024",out/"qmp",serial,extra,qmp_transport="stdio")
root_re=re.compile(r"\[QT-CMAKE\] root (\d+) (\d+) (\d+) (\d+)")
forbidden=("[QT-CMAKE] FAIL","[QT-CMAKE-STRICT] FAIL","[USER-FAULT]","[PANIC]","application failed:")
def read():
    s=serial.read_text(errors="replace") if serial.exists() else ""
    if any(n in s for n in forbidden):raise RuntimeError("guest reported failure; see serial.log")
    return s
def wait(marker,timeout=12,start=0):
    until=time.monotonic()+timeout
    while time.monotonic()<until:
        text=read()[start:]
        if marker in text or (marker.startswith("[QT-CMAKE-STRICT]") and marker in text.replace("\n[STDOUT] ","")):return
        time.sleep(.1)
    raise RuntimeError(f"missing real marker {marker!r}")
def shot(q,name):
    q.screendump(out/f"{name}.ppm")
    image=Image.open(out/f"{name}.ppm").convert("RGB")
    if image.size!=(1920,1080):raise RuntimeError(f"unexpected screen: {image.size}")
    image.save(out/f"{name}.png");return image
def close_point(image,rect):
    x,y,w,h=rect;pts=[]
    for yy in range(max(0,y-32),min(image.height,y)):
        for xx in range(max(0,x),min(image.width,x+45)):
            r,g,b=image.getpixel((xx,yy))
            if r>=180 and g<=125 and b<=125 and r>1.45*g and r>1.45*b:pts.append((xx,yy))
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
    motion(q,-2400,-2400);motion(q,x,y);time.sleep(.2)
def button(q,down):
    reply=q.execute("input-send-event",{"events":[{"type":"btn","data":{"button":"left","down":down}}]})
    if "error" in reply:raise RuntimeError(reply)
    time.sleep(.12)
def click(q,point):move(q,*point);button(q,True);button(q,False)
def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def matches(regex,timeout=12):
    until=time.monotonic()+timeout
    while time.monotonic()<until:
        m=regex.findall(read())
        if m:return tuple(map(int,m[-1]))
        time.sleep(.1)
    raise RuntimeError("missing real event geometry")
with (out/"qemu-stderr.log").open("wb") as err:
    proc=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err);q=Qmp(out/"qmp",reader=proc.stdout,writer=proc.stdin)
    try:
        q.connect(); entropy="trusted=ready source=virtio" if args.trusted else "trusted=not-ready source=none";wait(entropy,80)
        if args.trusted:wait("[VIRTIO-RNG] ready",80)
        wait("[QT-CMAKE-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=before",80);wait("[QT-CMAKE-STRICT] initial pthread unchanged; QThread::isMainThread=true",80);wait("[QT-CMAKE] actual rcc resource exact",80);wait("[QT-CMAKE-STRICT] WId nonzero stable before/after show",80);wait("[GUI-PRESENT] app=qt_cmake_consumer",80)
        x,y,w,h=matches(root_re,60);rect=(x,y,w,h)
        time.sleep(.8);initial=shot(q,"initial")
        click(q,(x+140,y+110));wait("[QT-CMAKE] actual clicked moc slot resource exact")
        time.sleep(.7);clicked=shot(q,"clicked")
        r=(x+24,y+22,x+384,y+62)
        changed=sum(1 for v in ImageChops.difference(initial.crop(r),clicked.crop(r)).getdata() if v!=(0,0,0))
        if changed<200:raise RuntimeError("actual label pixels did not change")
        click(q,close_point(clicked,rect));wait("[QT-CMAKE] PASS native CMake consumer");wait("[QT-CMAKE-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=after",30);wait("[GUI-EXIT] app=qt_cmake_consumer kind=0 code=0");wait("clients=0 (spawn slot freed)");time.sleep(.4);shot(q,"closed")
        if not args.trusted:assert "[VIRTIO-RNG] ready" not in read() and "trusted=ready" not in read()
        receipt={"status":"PASS","entropy":entropy,"strict_initial_stack":1048576,"strict_guard":4096,"initial_qthread_main":True,"native_wid_stable":True,"iso_sha256":digest(args.iso.resolve()),"serial_sha256":digest(serial),"root":rect,"changed_label_pixels":changed,"screenshots":{p.name:digest(p) for p in sorted(out.glob("*.png"))}}
        (out/"receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
        print("PASS independent CMake native Qt application with real moc and rcc",flush=True)
    finally:
        q.quit()
        try:proc.wait(timeout=5)
        except subprocess.TimeoutExpired:proc.terminate();proc.wait()
