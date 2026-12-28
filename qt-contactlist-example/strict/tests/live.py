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
    if any(m in s for m in ['[QT-CONTACT] FAIL','[USER-FAULT]','[PANIC]','application failed:']):raise RuntimeError('guest failure')
    return s
def wait(mark,timeout=90):
    until=time.monotonic()+timeout
    while time.monotonic()<until:
        if mark in read() or (mark.startswith("[QT-CONTACT-STRICT]") and mark in read().replace("\n[STDOUT] ","")):return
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
        q.connect(); entropy="trusted=ready source=virtio" if args.trusted else "trusted=not-ready source=none";wait(entropy)
        if args.trusted:wait("[VIRTIO-RNG] ready")
        wait("[QT-CONTACT-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=before")
        wait("[QT-CONTACT-STRICT] initial pthread unchanged; QThread::isMainThread=true")
        wait('[QT-CONTACT] original contact model and collapsed delegate ready')
        m=re.search(r'\[QT-CONTACT\] mapped (-?\d+) (-?\d+) (\d+) (\d+) delegate (\d+) (\d+) (\d+) (\d+)',read())
        assert m,m
        x,y,w,h,dx,dy,dw,dh=map(int,m.groups()); assert (w,h)==(320,480)
        assert 0<=dx<320 and 0<=dy<480 and 0<dw<=320 and 0<dh<120
        time.sleep(.7); first=snap(q,'initial')
        click=(x+dx+dw//3,y+dy+dh//2);move(q,*click);button(q,True);button(q,False)
        wait('[QT-CONTACT] PASS actual upstream delegate expanded')
        second=snap(q,'clicked')
        # Host-side independent framebuffer check: compare only the app content,
        # excluding its title bar, screen background, and compositor shadows.
        from PIL import ImageChops
        a=first.crop((x,y,x+w,y+h));b=second.crop((x,y,x+w,y+h))
        diff=ImageChops.difference(a,b); changed=sum(rgb!=(0,0,0) for rgb in diff.getdata()); assert changed>5000,changed
        wait('[QT-CONTACT-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=after')
        wait('[QT-CONTACT-STRICT] ordinary initial GUI thread exited cleanly')
        wait('[GUI-EXIT] app=qt_contactlist kind=0 code=0'); wait('gui_server: reaped client')
        if not args.trusted:assert '[VIRTIO-RNG] ready' not in read() and 'trusted=ready' not in read()
        marker=re.search(r'\[QT-CONTACT\] PASS actual upstream delegate expanded (\d+)->(\d+) with all 3 original contact fields',read());assert marker
        (out/'receipt.json').write_text(json.dumps({'status':'PASS','entropy':entropy,'initial_stack':1048576,'guard':4096,'ordinary_initial_thread':True,'extent':[x,y,w,h],'delegate_initial':[dx,dy,dw,dh],'click':click,'delegate_initial_final_height':list(map(int,marker.groups())),'changed_framebuffer_pixels':changed,'iso_sha256':sha(iso),'initial_screenshot_sha256':sha(out/'initial.png'),'clicked_screenshot_sha256':sha(out/'clicked.png'),'serial_sha256':sha(serial)},indent=2)+'\n')
        print('PASS original Qt Contact List example, actual expanded native contact fields, independent framebuffer, clean exit')
    finally:
        q.quit()
    try:p.wait(timeout=5)
    except subprocess.TimeoutExpired:p.terminate();p.wait()
