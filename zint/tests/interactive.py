from pathlib import Path
import sys,time,re,json,hashlib,subprocess,argparse
from PIL import Image
ap=argparse.ArgumentParser();ap.add_argument('iso',type=Path);ap.add_argument('out',type=Path);ap.add_argument('--os',type=Path,required=True);ap.add_argument('--firmware',type=Path,required=True);ap.add_argument('--trusted',action='store_true');args=ap.parse_args()
iso=args.iso.resolve();out=args.out.resolve();fw=args.firmware.resolve()
sys.path.insert(0,str(args.os.resolve()/'tools')); from qemu_test import Qmp,build_qemu_command,trusted_entropy_arguments
out.mkdir(); serial=out/'serial.log'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read():
    s=serial.read_text(errors='replace') if serial.exists() else ''
    if any(m in s for m in ['[PEG-E] FAIL','[USER-FAULT]','[PANIC]','application failed:']):raise RuntimeError('guest failure')
    return s
def wait(mark,timeout=90):
    until=time.monotonic()+timeout
    while time.monotonic()<until:
        if mark in read() or (mark.startswith("[PEG-E-STRICT]") and mark in read().replace("\n[STDOUT] ","")):return
        time.sleep(.1)
    raise RuntimeError(f'missing {mark}')
def motion(q,dx,dy):
    while dx or dy:
        x=max(-100,min(100,dx)); y=max(-100,min(100,dy))
        events=[{'type':'rel','data':{'axis':a,'value':v}} for a,v in [('x',x),('y',y)] if v]
        reply=q.execute('input-send-event',{'events':events}); assert 'error' not in reply,reply
        dx-=x;dy-=y;time.sleep(.07)
def move(q,x,y):
    motion(q,-2400,-2400); motion(q,x,y);time.sleep(.15)
def button(q,down):
    reply=q.execute('input-send-event',{'events':[{'type':'btn','data':{'button':'left','down':down}}]}); assert 'error' not in reply,reply
    time.sleep(.14)
def snap(q,name):
    q.screendump(out/(name+'.ppm'))
    image=Image.open(out/(name+'.ppm')).convert('RGB'); image.save(out/(name+'.png'))
    return image
extra=['-L',str(fw),'-nic','none','-smp','2'];extra=trusted_entropy_arguments(extra,'x86_64') if args.trusted else extra
command=build_qemu_command(iso,False,'tcg','1024',out/'qmp',serial,extra,qmp_transport='stdio')
with (out/'qemu-stderr.log').open('wb') as err:
    p=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err); q=Qmp(out/'qmp',reader=p.stdout,writer=p.stdin)
    try:
        q.connect()
        entropy="trusted=ready source=virtio" if args.trusted else "trusted=not-ready source=none"
        wait(entropy)
        if args.trusted:wait("[VIRTIO-RNG] ready")
        wait("[ZINT-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=before")
        wait("[GUI-PRESENT] app=zint-qt");wait("gui_server: desktop ready")
        time.sleep(2);snap(q,"before")
        print("READY",flush=True)
        for i in range(10):
            cmd=out/f"command-{i}.json"; until=time.monotonic()+120
            while not cmd.is_file() and time.monotonic()<until:time.sleep(.1)
            if not cmd.is_file():raise RuntimeError("no test action")
            for action in json.loads(cmd.read_text()):
                if "move" in action:move(q,*action["move"])
                elif "click" in action:move(q,*action["click"]);button(q,True);button(q,False)
                elif "key" in action:q.send_key(action["key"],40);time.sleep(.15)
                elif "text" in action:
                    names={" ":"spc","-":"minus","/":"slash",".":"dot"}
                    for ch in action["text"]:q.send_key([names.get(ch,ch)],40);time.sleep(.10)
                elif "delay" in action:time.sleep(action["delay"])
                elif "screenshot" in action:snap(q,action["screenshot"])
                elif "close" in action:
                    move(q,*action["close"]);button(q,True);button(q,False)
                    wait("[ZINT-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=after")
                    wait("[ZINT-STRICT] original application returned successfully on initial pthread")
                    wait("[GUI-EXIT] app=zint-qt kind=0 code=0");wait("gui_server: reaped client")
                    snap(q,"closed")
                    (out/"done-close").write_text("ok")
                    break
            (out/f"done-{i}").write_text("ok")
            if (out/"done-close").exists():break
    finally:
        q.quit()
    try:p.wait(timeout=5)
    except subprocess.TimeoutExpired:p.terminate();p.wait()
