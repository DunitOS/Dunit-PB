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
actions=[]
root_re=re.compile(r"\[QT-RELATED\] root id=(\d+) (-?\d+) (-?\d+) (\d+) (\d+)")
menu_re=re.compile(r"\[QT-RELATED\] popup id=(\d+) (-?\d+) (-?\d+) (\d+) (\d+) first=(-?\d+),(-?\d+)")
forbidden=("[QT-RELATED] FAIL","[USER-FAULT]","[PANIC]","application failed:")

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
def last(pattern,start=0):
    until=time.monotonic()+15
    while time.monotonic()<until:
        matches=list(pattern.finditer(read()[start:]))
        if matches:return tuple(map(int,matches[-1].groups()))
        time.sleep(.1)
    raise RuntimeError("no scoped native geometry")
def popup_rect_changed(q,name,before,geometry):
    image=shot(q,name);_,x,y,w,h,ax,ay=geometry
    crop=image.crop((x,y,x+w,y+h));old=before.crop((x,y,x+w,y+h))
    # A mapped, real popup must change a substantial area in the actual screen.
    changed=sum(a!=b for a,b in zip(crop.getdata(),old.getdata()))
    if changed < w*h//3:raise RuntimeError("native popup did not visibly map")
    return image

with (out/"qemu-stderr.log").open("wb") as err:
    proc=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err)
    q=Qmp(out/"qmp",reader=proc.stdout,writer=proc.stdin)
    try:
        q.connect(); wait("[QT-RELATED] native QtWidgets pid=",80)
        rid,x,y,w,h=last(root_re)
        time.sleep(.8);before=shot(q,"parent")
        button_point=(x+130,y+56);click(q,button_point)
        wait("[QT-RELATED] opened count=1")
        m=last(menu_re)
        mid,mx,my,mw,mh,ax,ay=m
        assert mid and mid!=rid and abs(mx-(x+24))<=8 and abs(my-(y+80))<=8
        time.sleep(.7);popup_rect_changed(q,"popup",before,m)
        click(q,(mx+ax,my+ay)); wait("[QT-RELATED] first action count=1")
        wait("[QT-RELATED] hidden count=1")
        time.sleep(.7);active=shot(q,"action")
        if not near(active.getpixel((x+300,y+200)),(132,232,114)):raise RuntimeError("parent did not update after action")
        offset=len(read());click(q,button_point);wait("[QT-RELATED] opened count=2",start=offset)
        m2=last(menu_re,offset);assert m2[0]!=rid # Qt may recreate the platform object on hide/show
        time.sleep(.7);popup_rect_changed(q,"popup-reopened",active,m2)
        click(q,(x+w-30,y+h-30));wait("[QT-RELATED] hidden count=2",start=offset)
        time.sleep(.7);dismissed=shot(q,"dismissed")
        if not near(dismissed.getpixel((x+300,y+200)),(132,232,114)):raise RuntimeError("parent lost state on outside dismiss")
        if read().count("[QT-RELATED] first action count=")!=1:raise RuntimeError("outside dismissal triggered action")
        click(q,close_point(dismissed,(x,y,w,h)))
        wait("[QT-RELATED] OK scoped native menu action/dismiss and parent survival")
        wait("[GUI-EXIT] app=multi_surface_witness kind=0 code=0")
        wait("gui_server: reaped client")
        time.sleep(.4);shot(q,"closed")
        native_map=[tuple(map(int,m)) for m in re.findall(r"\[DUNIT-QPA\] created qt=(\d+) native=(\d+) parent=(\d+) role=(\d+)",read())]
        assert len(native_map)==3
        assert native_map[0][0]==rid and native_map[0][2:]==(0,0)
        assert native_map[1][0]==mid and native_map[1][2:]==(native_map[0][1],1)
        assert native_map[2][0]==m2[0] and native_map[2][2:]==(native_map[0][1],1)
        assert len({m[1] for m in native_map})==3
        receipt={"status":"PASS","iso_sha256":digest(args.iso.resolve()),"serial_sha256":digest(serial),"native_map":native_map,
                 "root":[rid,x,y,w,h],"popup":m,"reopened":m2,
                 "screenshots":{p.name:digest(p) for p in sorted(out.glob("*.png"))}}
        (out/"receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
        print("PASS real QtWidgets QMenu action/outside dismissal and parent survives",flush=True)
    finally:
        q.quit()
        try:proc.wait(timeout=5)
        except subprocess.TimeoutExpired:proc.terminate();proc.wait()
