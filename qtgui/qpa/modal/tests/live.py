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
root_re=re.compile(r"\[QT-MODAL\] root ([AB]) id=(\d+) (-?\d+) (-?\d+) (\d+) (\d+)")
dialog_re=re.compile(r"\[QT-MODAL\] dialog run=(\d+) id=(\d+) (-?\d+) (-?\d+) (\d+) (\d+) cancel=(-?\d+),(-?\d+)")
forbidden=("[QT-MODAL] FAIL","[USER-FAULT]","[PANIC]","application failed:")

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
def root(name):
    until=time.monotonic()+15
    while time.monotonic()<until:
        matches=[tuple(map(int,m.groups()[1:])) for m in root_re.finditer(read()) if m.group(1)==name]
        if matches:return matches[-1]
        time.sleep(.1)
    raise RuntimeError("no scoped native root "+name)
def dialog(run):
    until=time.monotonic()+15
    while time.monotonic()<until:
        matches=[tuple(map(int,m.groups()[1:])) for m in dialog_re.finditer(read()) if int(m.group(1))==run]
        if matches:return matches[-1]
        time.sleep(.1)
    raise RuntimeError("native modal dialog failed to map")
def visibly_changed(before,after,m):
    _,x,y,w,h,_,_=m
    before=before.crop((x,y,x+w,y+h));after=after.crop((x,y,x+w,y+h))
    if sum(a!=b for a,b in zip(before.getdata(),after.getdata()))<w*h//3:
        raise RuntimeError("modal dialog not visibly mapped")
def click_cancel(q,m):
    _,x,y,w,h,cx,cy=m;click(q,(x+cx,y+cy))

with (out/"qemu-stderr.log").open("wb") as err:
    proc=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err)
    q=Qmp(out/"qmp",reader=proc.stdout,writer=proc.stdin)
    try:
        q.connect();wait("[QT-MODAL] native QtWidgets pid=",80)
        aid,ax,ay,aw,ah=root("A");bid,bx,by,bw,bh=root("B")
        if aid==bid:raise RuntimeError("root identities not independent")
        time.sleep(.7);before=shot(q,"both")
        # Raise A from its visible right-hand body. B remains separately
        # selectable at its left-hand button outside A's rectangle.
        click(q,(ax+aw-32,ay+200));click(q,(ax+130,ay+56))
        wait("[QT-MODAL] opening run=1 mode=1")
        m=dialog(1);assert m[0] not in (aid,bid)
        time.sleep(.5);visible=shot(q,"window-modal");visibly_changed(before,visible,m)
        # A is blocked. Clicking its second open button outside the dialog
        # may not cause a second dialog. B is independent and remains usable.
        a_attempt=(ax+45,ay+116)
        if m[1]<=a_attempt[0]<m[1]+m[3] and m[2]<=a_attempt[1]<m[2]+m[4]:
            raise RuntimeError("parent test button obscured by modal")
        click(q,a_attempt);time.sleep(.4)
        assert "[QT-MODAL] opening run=2" not in read()
        b_button=(bx+100,by+56);click(q,b_button);wait("[QT-MODAL] B ordinary click=1")
        # B may now overlap the modal; raise A's modal by clicking its visible
        # right/body region away from action, then click actual Cancel.
        click_cancel(q,m);wait("[QT-MODAL] canceled run=1 Bclicks=1")
        time.sleep(.5);post=shot(q,"window-modal-canceled")
        click(q,(ax+aw-32,ay+200));click(q,(ax+130,ay+116))
        wait("[QT-MODAL] opening run=2 mode=2")
        m2=dialog(2);assert m2[0] not in (aid,bid,m[0])
        time.sleep(.5);visible2=shot(q,"app-modal");visibly_changed(post,visible2,m2)
        click(q,b_button);time.sleep(.7)
        if "[QT-MODAL] B ordinary click=2" in read():raise RuntimeError("application modal did not block independent root")
        blocked=shot(q,"app-modal-blocked")
        click_cancel(q,m2);wait("[QT-MODAL] canceled run=2 Bclicks=1")
        click(q,b_button);wait("[QT-MODAL] B ordinary click=2")
        time.sleep(.4);recovered=shot(q,"both-recovered")
        click(q,(ax+aw-32,ay+200));time.sleep(.4);raised=shot(q,"a-raised")
        click(q,close_point(raised,(ax,ay,aw,ah)));time.sleep(.4);one=shot(q,"b-survives")
        click(q,close_point(one,(bx,by,bw,bh)))
        wait("[QT-MODAL] OK modal scope, cancellation and parent recovery")
        wait("[GUI-EXIT] app=multi_surface_witness kind=0 code=0")
        wait("gui_server: reaped client")
        time.sleep(.4);shot(q,"closed")
        native_map=[tuple(map(int,m)) for m in re.findall(r"\[DUNIT-QPA\] created qt=(\d+) native=(\d+) parent=(\d+) role=(\d+)",read())]
        by_qt={a:(b,c,d) for a,b,c,d in native_map}
        assert len(by_qt)==4 and len({v[0] for v in by_qt.values()})==4
        assert by_qt[aid][1:]==(0,0) and by_qt[bid][1:]==(0,0)
        assert by_qt[m[0]][1:]==(by_qt[aid][0],3) and by_qt[m2[0]][1:]==(by_qt[aid][0],4)
        receipt={"status":"PASS","iso_sha256":digest(args.iso.resolve()),"serial_sha256":digest(serial),
                 "native_map":native_map,"blocked_window_click":a_attempt,"blocked_application_click":b_button,
                 "root_a":[aid,ax,ay,aw,ah],"root_b":[bid,bx,by,bw,bh],
                 "window_modal":m,"application_modal":m2,
                 "screenshots":{p.name:digest(p) for p in sorted(out.glob("*.png"))}}
        (out/"receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
        print("PASS actual QtWidgets two modal scopes and Cancel/recovery",flush=True)
    finally:
        q.quit()
        try:proc.wait(timeout=5)
        except subprocess.TimeoutExpired:proc.terminate();proc.wait()
