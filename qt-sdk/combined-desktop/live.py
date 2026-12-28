#!/usr/bin/env python3
"""Exercise only ordinary DWM user input, with real QMP screenshots/IPC markers."""
from pathlib import Path
import argparse, re, sys, time, subprocess, json, hashlib, base64
from PIL import Image,ImageChops
ap=argparse.ArgumentParser()
ap.add_argument("iso",type=Path);ap.add_argument("out",type=Path)
ap.add_argument("--os",type=Path,required=True);ap.add_argument("--firmware",type=Path,required=True);ap.add_argument("--trusted",action="store_true")
args=ap.parse_args();sys.path.insert(0,str(args.os.resolve()/"tools"))
from qemu_test import Qmp,build_qemu_command,trusted_entropy_arguments
out=args.out.resolve();out.mkdir();serial=out/"serial.log"
extra=["-L",str(args.firmware.resolve()),"-nic","none","-smp","2"];extra=trusted_entropy_arguments(extra,"x86_64") if args.trusted else extra
command=build_qemu_command(args.iso.resolve(),False,"tcg","1024",out/"qmp",serial,extra,qmp_transport="stdio")
root_re=re.compile(r"\[QT-UITOOLS\] mapped (\d+) (\d+) (\d+) (\d+)")
forbidden=("[QT-PRINT] FAIL","[QT-UITOOLS] FAIL","[QT-UITOOLS-STRICT] FAIL","[USER-FAULT]","[PANIC]","application failed:")
def read():
    s=serial.read_text(errors="replace") if serial.exists() else ""
    if any(n in s for n in forbidden):raise RuntimeError("guest reported failure; see serial.log")
    return s
def wait(marker,timeout=12,start=0):
    until=time.monotonic()+timeout
    while time.monotonic()<until:
        text=read()[start:]
        if marker in text or (marker.startswith("[QT-UITOOLS-STRICT]") and marker in text.replace("\n[STDOUT] ","")):return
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
        wait("[QT-UITOOLS-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=before",80)
        wait("[QT-UITOOLS-STRICT] initial pthread unchanged; QThread::isMainThread=true",80)
        wait("[QT-UITOOLS] loaded real .ui widget tree, button checkable, label hidden",80)
        wait("[QT-COMBINED-DESKTOP] SVG renderer, image plugin and widget exact pixels")
        wait("[QT-PRINT] PASS")
        s=read(); m=re.search(r'\[QT-PRINT\] PASS (\d+) (\d+) ([0-9a-f]{64}) clean file',s)
        assert m,m; size,count,digest_pdf=int(m[1]),int(m[2]),m[3]
        chunks=re.findall(r'\[QT-PRINT\] CHUNK (\d+) ([A-Za-z0-9+/=]+)',s)
        assert [int(i) for i,_ in chunks]==list(range(count))
        data=b''.join(base64.b64decode(b,validate=True) for _,b in chunks)
        assert len(data)==size and hashlib.sha256(data).hexdigest()==digest_pdf
        pdf=out/'native.pdf';pdf.write_bytes(data)
        info=subprocess.check_output(['pdfinfo',str(pdf)],text=True)
        assert re.search(r'^Pages:\s+2$',info,re.M)
        assert re.search(r'^Page size:\s+595(?:\.\d+)? x 842(?:\.\d+)? pts \(A4\)$',info,re.M),info
        pdf_pages=[]
        for page,word,color in [(1,'ONE',(215,39,48)),(2,'TWO',(32,87,211))]:
            txt=subprocess.check_output(['pdftotext','-f',str(page),'-l',str(page),str(pdf),'-'],text=True)
            assert f'DUNIT PRINT PAGE {word}' in txt,txt
            other='TWO' if word=='ONE' else 'ONE'; assert f'DUNIT PRINT PAGE {other}' not in txt
            prefix=out/f'page-{page}'; subprocess.run(['pdftoppm','-f',str(page),'-l',str(page),'-singlefile','-r','72','-png',str(pdf),str(prefix)],check=True)
            image=Image.open(prefix.with_suffix('.png')).convert('RGB'); observed=image.getpixel((180,140))
            assert all(abs(a-b)<=1 for a,b in zip(observed,color)),(observed,color)
            pdf_pages.append({'page':page,'text':f'DUNIT PRINT PAGE {word}','pixel':[180,140],'rgb':observed,'raster_extent':image.size})
        (out/'pdfinfo.txt').write_text(info)
        x,y,w,h=matches(root_re,60);rect=(x,y,w,h);assert (w,h)==(400,180)
        time.sleep(.8);initial=shot(q,"initial")
        assert initial.getpixel((x+340,y+100))!=(49,203,120)
        click(q,(x+100,y+45));wait("[QT-UITOOLS] PASS actual XML signal-slot connection revealed label after click")
        time.sleep(.7);clicked=shot(q,"clicked")
        assert clicked.getpixel((x+340,y+100))==(49,203,120)
        r=(x+24,y+88,x+374,y+130)
        changed=sum(1 for v in ImageChops.difference(initial.crop(r),clicked.crop(r)).getdata() if v!=(0,0,0))
        assert changed>2000,changed
        click(q,close_point(clicked,rect));wait("[QT-UITOOLS-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=after",30)
        wait("[GUI-EXIT] app=qt_uitools kind=0 code=0");wait("clients=0 (spawn slot freed)")
        time.sleep(.4);shot(q,"closed")
        if not args.trusted:assert "[VIRTIO-RNG] ready" not in read() and "trusted=ready" not in read()
        receipt={"status":"PASS","entropy":entropy,"strict_initial_stack":1048576,"strict_guard":4096,"initial_qthread_main":True,"native_wid_stable":True,"iso_sha256":digest(args.iso.resolve()),"serial_sha256":digest(serial),"root":rect,"changed_label_pixels":changed,"svg_renderer_plugin_widget_exact":True,"pdf_sha256":digest_pdf,"pdf_size":size,"pdf_pages":pdf_pages,"screenshots":{p.name:digest(p) for p in sorted(out.glob("*.png"))}}
        (out/"receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
        print("PASS real Qt QUiLoader form, XML connection, native click, repaint and close",flush=True)
    finally:
        q.quit()
        try:proc.wait(timeout=5)
        except subprocess.TimeoutExpired:proc.terminate();proc.wait()
