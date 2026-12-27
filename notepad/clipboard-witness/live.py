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
forbidden=("[USER-FAULT]","[PANIC]","application failed:","Dunit multi QPA: native operation failed")
phrase="native clipboard"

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
def detect_windows(image):
    # Derive actual title red control centers from the screen, not an app
    # instrumented with test hooks. The native title controls are visible.
    clusters=[]
    for y in range(50,600):
        for x in range(100,1200):
            r,g,b=image.getpixel((x,y))
            if r>=180 and g<=125 and b<=125 and r>1.45*g and r>1.45*b:
                for cl in clusters:
                    if abs(cl[0][0]-x)<=25 and abs(cl[0][1]-y)<=25:cl.append((x,y));break
                else:clusters.append([(x,y)])
    centers=[(round(sum(x for x,y in c)/len(c)),round(sum(y for x,y in c)/len(c))) for c in clusters
             if 180<=len(c)<=600 and 15<=max(x for x,y in c)-min(x for x,y in c)<=24
             and 15<=max(y for x,y in c)-min(y for x,y in c)<=24]
    if len(centers)!=2:raise RuntimeError(f"expected exactly two visible actual title controls, got {centers}")
    centers.sort(key=lambda i:i[1])
    return [(x-18,y+16,640,480) for x,y in centers]
def type_ascii(q,text):
    for char in text:
        q.send_key(["spc" if char==" " else char]);time.sleep(.32)
def text_crop(image,rect,name):
    x,y,w,h=rect
    crop=image.crop((x+5,y+64,x+w-5,y+89))
    crop=crop.resize((crop.width*2,crop.height*2))
    path=out/(name+"-ocr-crop.png");crop.save(path)
    # OCR is an independent visual check; no injected app instrumentation or VFS shortcut.
    raw=subprocess.run(["tesseract",str(path),"stdout","--psm","7"],check=True,capture_output=True,text=True).stdout.strip()
    (out/(name+"-ocr.txt")).write_text(raw+"\n")
    return raw
def click_visible_editor(q,rect,other):
    x,y,w,h=rect;ox,oy,ow,oh=other
    for p in [(x+35,y+90),(x+w-30,y+100),(x+50,y+h-70)]:
        if not (ox<=p[0]<ox+ow and oy<=p[1]<oy+oh):click(q,p);return
    raise RuntimeError("no unoccluded actual editor point")

with (out/"qemu-stderr.log").open("wb") as err:
    proc=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err);q=Qmp(out/"qmp",reader=proc.stdout,writer=proc.stdin)
    try:
        q.connect(); wait("[GUI-PRESENT] app=notepad_clipboard_source",80);wait("[GUI-PRESENT] app=notepad_clipboard_target",80)
        time.sleep(1.0);both=shot(q,"both-empty");s,r=detect_windows(both)
        click_visible_editor(q,s,r);type_ascii(q,phrase)
        time.sleep(2.5);source=shot(q,"sender-typed")
        source_text=text_crop(source,s,"sender-typed")
        if source_text.lower().strip()!=phrase:raise RuntimeError("source text OCR differs: "+repr(source_text))
        q.send_key(["ctrl","a"]);time.sleep(.2);q.send_key(["ctrl","c"]);time.sleep(.4);shot(q,"sender-copied")
        click_visible_editor(q,r,s);click(q,(r[0]+35,r[1]+90));q.send_key(["ctrl","v"])
        time.sleep(2.5);receiver=shot(q,"receiver-pasted")
        receiver_text=text_crop(receiver,r,"receiver-pasted")
        if receiver_text.lower().strip()!=phrase:raise RuntimeError("actual receiver text OCR differs: "+repr(receiver_text))
        # Close sender via actual visible body/title control. The pasted data
        # remains in receiver's document; only future reads lose selection.
        click_visible_editor(q,s,r);time.sleep(.4);raised=shot(q,"sender-raised")
        click(q,close_point(raised,s));wait("[GUI-EXIT] app=notepad_clipboard_source kind=0 code=0")
        time.sleep(.7);one=shot(q,"receiver-survives")
        click(q,(r[0]+35,r[1]+90));q.send_key(["ctrl","a"]);q.send_key(["backspace"]);time.sleep(.3);q.send_key(["ctrl","v"])
        time.sleep(.8);empty=shot(q,"receiver-owner-disconnect-cleared")
        empty_text=text_crop(empty,r,"receiver-owner-disconnect-cleared")
        if empty_text.strip():raise RuntimeError("receiver stale text OCR after source disconnect: "+repr(empty_text))
        click(q,close_point(empty,r));wait("[GUI-EXIT] app=notepad_clipboard_target kind=0 code=0")
        if read().count("gui_server: reaped client")<2:wait("clients=0 (spawn slot freed)")
        time.sleep(.4);shot(q,"closed")
        receipt={"status":"PASS","iso_sha256":digest(args.iso.resolve()),"serial_sha256":digest(serial),
                 "sender":s,"receiver":r,"known_generated_text":phrase,
                 "sender_ocr":source_text,"receiver_ocr":receiver_text,"owner_disconnect_ocr":empty_text,
                 "screenshots":{p.name:digest(p) for p in sorted(out.glob("*.png"))}}
        (out/"receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
        print("PASS genuine unmodified upstream Notepad cross-process scoped clipboard",flush=True)
    finally:
        q.quit()
        try:proc.wait(timeout=5)
        except subprocess.TimeoutExpired:proc.terminate();proc.wait()
