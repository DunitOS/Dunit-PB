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
root_re=re.compile(r"\[QT-INPUT\] root (\d+) (\d+) (\d+) (\d+)")
menu_re=re.compile(r"\[QT-INPUT\] menu (\d+) (\d+) (\d+) (\d+) action (\d+) (\d+)")
wheel_re=re.compile(r"\[QT-INPUT\] wheel angle=(-?\d+) before=(\d+) after=(\d+) mods=(\d+) inverted=(\d+)")
forbidden=("[QT-INPUT] FAIL","[USER-FAULT]","[PANIC]","application failed:")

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
def matches(regex,timeout=12):
    until=time.monotonic()+timeout
    while time.monotonic()<until:
        m=regex.findall(read())
        if m:return tuple(map(int,m[-1]))
        time.sleep(.1)
    raise RuntimeError("missing real event geometry")
def event(q,t,data):
    result=q.execute("input-send-event",{"events":[{"type":t,"data":data}]})
    if "error" in result:raise RuntimeError(result)
def mouse(q,name,down):event(q,"btn",{"button":name,"down":down});time.sleep(.12)
def key(q,name,down):event(q,"key",{"key":{"type":"qcode","data":name},"down":down});time.sleep(.18)
def click_named(q,point,name):
    move(q,*point);mouse(q,name,True);mouse(q,name,False)
with (out/"qemu-stderr.log").open("wb") as err:
    proc=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err);q=Qmp(out/"qmp",reader=proc.stdout,writer=proc.stdin)
    try:
        q.connect(); wait("[GUI-PRESENT] app=qt_physical_input",80)
        x,y,w,h=matches(root_re,60);rect=(x,y,w,h)
        time.sleep(.8);initial=shot(q,"initial")
        click(q,(x+100,y+22))
        mouse(q,"wheel-down",True);mouse(q,"wheel-down",False)
        wait("[QT-INPUT] wheel angle=-120")
        time.sleep(.5);down=shot(q,"wheel-down")
        mouse(q,"wheel-up",True);mouse(q,"wheel-up",False)
        wait("[QT-INPUT] wheel angle=120")
        time.sleep(.5);up=shot(q,"wheel-up")
        rows=[tuple(map(int,m)) for m in wheel_re.findall(read())]
        if len(rows)!=2 or not (rows[0][0]==-120 and rows[0][2]>rows[0][1] and rows[1][0]==120 and rows[1][2]<rows[1][1]) or any(m[4] for m in rows):raise RuntimeError(f"physical wheel direction failed: {rows}")
        click(q,(x+100,y+40));move(q,x+100,y+115);key(q,"shift",True);mouse(q,"left",True);mouse(q,"left",False);key(q,"shift",False)
        wait("[QT-INPUT] Shift click selected=");time.sleep(.3);shot(q,"shift-selection")
        q.send_key(["ctrl","l"]);wait("[QT-INPUT] Ctrl+L activated")
        click_named(q,(x+180,y+150),"right");wait("[QT-INPUT] real mouse context menu")
        mx,my,mw,mh,ax,ay=matches(menu_re);time.sleep(.8);shot(q,"context-menu")
        click(q,(mx+ax,my+ay));wait("[QT-INPUT] context action triggered");time.sleep(.5);closed=shot(q,"context-dismissed")
        click(q,close_point(closed,rect));wait("[QT-INPUT] PASS all ordinary input checks");wait("[GUI-EXIT] app=qt_physical_input kind=0 code=0");wait("clients=0 (spawn slot freed)");time.sleep(.4);shot(q,"closed")
        receipt={"status":"PASS","iso_sha256":digest(args.iso.resolve()),"serial_sha256":digest(serial),"root":rect,"wheel":rows,"menu":[mx,my,mw,mh,ax,ay],"screenshots":{p.name:digest(p) for p in sorted(out.glob("*.png"))}}
        (out/"receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
        print("PASS physical Qt wheel both directions, modifier selection/shortcut and context action",flush=True)
    finally:
        q.quit()
        try:proc.wait(timeout=5)
        except subprocess.TimeoutExpired:proc.terminate();proc.wait()
