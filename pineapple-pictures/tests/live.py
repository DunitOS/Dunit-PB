#!/usr/bin/env python3
from pathlib import Path
import argparse,sys,time,subprocess,json,hashlib
from PIL import Image
ap=argparse.ArgumentParser();ap.add_argument('iso',type=Path);ap.add_argument('out',type=Path);ap.add_argument('--os',type=Path,required=True);ap.add_argument('--firmware',type=Path,required=True);a=ap.parse_args()
sys.path.insert(0,str(a.os.resolve()/'tools'));from qemu_test import Qmp,build_qemu_command
out=a.out.resolve();out.mkdir();serial=out/'serial.log';cmd=build_qemu_command(a.iso.resolve(),False,'tcg','1024',out/'qmp',serial,['-L',str(a.firmware.resolve()),'-nic','none','-smp','2'],qmp_transport='stdio')
def wait(marker,timeout=80):
    deadline=time.monotonic()+timeout
    while time.monotonic()<deadline:
        s=serial.read_text(errors='replace') if serial.exists() else ''
        if any(m in s for m in ['[USER-FAULT]','[PANIC]','application failed:']):raise RuntimeError('native failure')
        if marker in s:return
        time.sleep(.15)
    raise RuntimeError('missing native marker '+marker)
def shot(q,name):
    q.screendump(out/(name+'.ppm'));img=Image.open(out/(name+'.ppm')).convert('RGB');assert img.size==(1920,1080);img.save(out/(name+'.png'));return img
def motion(q,dx,dy):
    while dx or dy:
        x=max(-100,min(100,dx));y=max(-100,min(100,dy));r=q.execute('input-send-event',{'events':[{'type':'rel','data':{'axis':k,'value':v}} for k,v in [('x',x),('y',y)] if v]});assert 'error' not in r;dx-=x;dy-=y;time.sleep(.04)
def click(q,x,y):
    motion(q,-2400,-2400);motion(q,x,y);time.sleep(.2)
    for down in (True,False):
        r=q.execute('input-send-event',{'events':[{'type':'btn','data':{'button':'left','down':down}}]});assert 'error' not in r;time.sleep(.12)
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def key(q,*keys):
    r=q.execute('send-key',{'keys':[{'type':'qcode','data':k} for k in keys], 'hold-time':80}); assert 'error' not in r; time.sleep(.20)
with (out/'qemu-stderr.log').open('wb') as err:
    proc=subprocess.Popen(cmd,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err);q=Qmp(out/'qmp',reader=proc.stdout,writer=proc.stdin)
    try:
        q.connect(); wait('gui_server: desktop ready');wait('[GUI-PRESENT] app=pineapple');time.sleep(2);shot(q,'startup');print('READY',flush=True)
        n=1
        while True:
            request=out/f'command-{n}.json'
            deadline=time.monotonic()+180
            while not request.exists():
                if time.monotonic()>deadline: raise RuntimeError('command timeout')
                time.sleep(.15)
            action=json.loads(request.read_text())
            if 'click' in action: click(q,*action['click'])
            if 'key' in action: key(q,*action['key'])
            if 'text' in action:
                for ch in action['text']:
                    k={'/':'slash','-':'minus','.':'dot',' ':'spc'}.get(ch,ch);key(q,k)
            if 'park' in action:motion(q,-2400,-2400)
            if 'duration' in action:time.sleep(action['duration'])
            if 'shot' in action:shot(q,action['shot'])
            if 'exit' in action:
                wait('[GUI-EXIT] app=pineapple kind=0 code=0');wait('clients=0 (spawn slot freed)');shot(q,'closed');print('PASS clean close',flush=True);break
            print(f'DONE {n}',flush=True);n+=1
    finally:
        q.quit()
        try:proc.wait(timeout=5)
        except subprocess.TimeoutExpired:proc.terminate();proc.wait()
