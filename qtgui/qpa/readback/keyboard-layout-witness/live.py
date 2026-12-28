#!/usr/bin/env python3
"""Exercise only ordinary DWM user input, with real QMP screenshots/IPC markers."""
from pathlib import Path
import argparse, re, sys, time, subprocess, json, hashlib
from PIL import Image,ImageChops
ap=argparse.ArgumentParser()
ap.add_argument("iso",type=Path);ap.add_argument("out",type=Path)
ap.add_argument("--layout",choices=("us","ru"),required=True);ap.add_argument("--os",type=Path,required=True);ap.add_argument("--firmware",type=Path,required=True)
args=ap.parse_args();sys.path.insert(0,str(args.os.resolve()/"tools"))
from qemu_test import Qmp,build_qemu_command
out=args.out.resolve();out.mkdir();serial=out/"serial.log"
command=build_qemu_command(args.iso.resolve(),False,"tcg","1024",out/"qmp",serial,["-L",str(args.firmware.resolve()),"-nic","none","-smp","2"],qmp_transport="stdio")
root_re=re.compile(r"\[KEYBOARD-QT\] root ([AB]) (\d+) (\d+) (\d+) (\d+)")
text_re=re.compile(r"\[KEYBOARD-QT\] text ([AB]) changes=(\d+) bytes=(\d+) hex=([0-9a-f]+)")
colors={"A":(225,82,44),"B":(25,143,188)}
forbidden=("[KEYBOARD-QT] FAIL","[USER-FAULT]","[PANIC]","application failed:")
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
def root(name):
    until=time.monotonic()+35
    while time.monotonic()<until:
        m=[tuple(map(int,values[1:])) for values in root_re.findall(read()) if values[0]==name]
        if m:return m[-1]
        time.sleep(.1)
    raise RuntimeError("actual root unavailable: "+name)
def visible_point(image,name,rect):
    x,y,w,h=rect;color=colors[name]
    for yy in range(y+100,min(image.height,y+h-12),12):
        for xx in range(x+12,min(image.width,x+w-12),12):
            if all(all(abs(c-d)<=25 for c,d in zip(image.getpixel((xx+dx,yy+dy)),color)) for dx,dy in [(0,0),(-3,0),(3,0),(0,-3),(0,3)]):return xx,yy
    raise RuntimeError("actual unoccluded focus target unavailable: "+name)
def focus(q,name,image,rect):
    click(q,visible_point(image,name,rect));time.sleep(.4);x,y,w,h=rect;click(q,(x+110,y+56));time.sleep(.3)
def send(q,keys):q.send_key(keys);time.sleep(.33)
def history(side):return [(int(n),int(b),bytes.fromhex(t).decode('utf-8')) for s,n,b,t in text_re.findall(read()) if s==side]
app="qt_keyboard_"+args.layout
expectedA="приветПёЁ№" if args.layout=="ru" else "ghbdtnG#"
expectedB="мирМ" if args.layout=="ru" else "vbhV"
with (out/"qemu-stderr.log").open("wb") as err:
    proc=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err);q=Qmp(out/"qmp",reader=proc.stdout,writer=proc.stdin)
    try:
        q.connect(); wait("[KEYBOARD-QT] layout witness "+args.layout,80);wait("[GUI-PRESENT] app="+app,80)
        a,b=root("A"),root("B");time.sleep(.8);both=shot(q,"both-empty")
        focus(q,"A",both,a)
        for k in "ghbdtn":send(q,[k])
        send(q,["shift","g"]);send(q,["grave_accent"]);send(q,["shift","grave_accent"]);send(q,["shift","3"])
        wait("[KEYBOARD-QT] exact A");time.sleep(.7);a_text=shot(q,"a-typed")
        if history("B"):raise RuntimeError("unfocused B received text")
        send(q,["ctrl","a"]);wait("[KEYBOARD-QT] Ctrl+A selected exact A without text");time.sleep(.4);a_sel=shot(q,"a-selected")
        focus(q,"B",a_sel,b)
        for k in "vbh":send(q,[k])
        send(q,["shift","v"]);wait("[KEYBOARD-QT] exact B");time.sleep(.6);b_text=shot(q,"b-typed")
        ah,bh=history("A"),history("B")
        if ah!=[(i,len(expectedA[:i].encode()),expectedA[:i]) for i in range(1,len(expectedA)+1)] or bh!=[(i,len(expectedB[:i].encode()),expectedB[:i]) for i in range(1,len(expectedB)+1)]:raise RuntimeError("actual typed UTF-8 histories differ")
        click(q,close_point(b_text,b));wait("[KEYBOARD-QT] PASS side=B");time.sleep(.5);one=shot(q,"a-survives")
        click(q,close_point(one,a));wait("[KEYBOARD-QT] PASS side=A");wait("[GUI-EXIT] app="+app+" kind=0 code=0");wait("clients=0 (spawn slot freed)");time.sleep(.4);shot(q,"closed")
        receipt={"status":"PASS","layout":args.layout,"iso_sha256":digest(args.iso.resolve()),"serial_sha256":digest(serial),"roots":{"A":a,"B":b},"physical_keys":{"A":["g","h","b","d","t","n","shift+g","grave_accent","shift+grave_accent","shift+3"],"B":["v","b","h","shift+v"]},"text_histories":{"A":ah,"B":bh},"ctrl_a_exact":True,"screenshots":{p.name:digest(p) for p in sorted(out.glob("*.png"))}}
        (out/"receipt.json").write_text(json.dumps(receipt,indent=2,ensure_ascii=False)+"\n")
        print("PASS physical Qt keyboard "+args.layout+" text + modifier + focus",flush=True)
    finally:
        q.quit()
        try:proc.wait(timeout=5)
        except subprocess.TimeoutExpired:proc.terminate();proc.wait()
