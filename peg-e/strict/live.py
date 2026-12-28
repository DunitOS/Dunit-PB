from pathlib import Path
import sys,time,re,json,hashlib,subprocess,argparse
from PIL import Image
ap=argparse.ArgumentParser();ap.add_argument('iso',type=Path);ap.add_argument('out',type=Path);ap.add_argument('--os',type=Path,required=True);ap.add_argument('--firmware',type=Path,required=True);ap.add_argument('--trusted',action='store_true');args=ap.parse_args()
iso=args.iso.resolve();out=args.out.resolve();fw=args.firmware.resolve()
sys.path.insert(0,str(args.os.resolve()/'tools')); from qemu_test import Qmp,build_qemu_command,trusted_entropy_arguments
assert hashlib.sha256(iso.read_bytes()).hexdigest()=="bc9c81272be76185aa11ea10a0a2cde82fcbace8230a347026fd08519263e300", "unqualified ISO"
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
        wait("[PEG-E-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=before")
        wait("[GUI-PRESENT] app=peg-e");wait("gui_server: desktop ready")
        time.sleep(2);first=snap(q,"before")
        # Select a legal jump from the actual rendered randomized peg board.
        # Erode the blue mask to separate adjacent round pegs; use the actual
        # component centers and distinguish empty holes from background by the
        # original dark ring. No internal game state or generated image.
        from PIL import ImageFilter
        import statistics,math
        x0,y0,x1,y1=301,191,699,533
        is_blue=lambda rgb: rgb[2]>rgb[0]+70 and rgb[2]>rgb[1]+40
        crop=first.crop((x0,y0,x1,y1))
        mask=Image.new("L",crop.size);mask.putdata([255 if is_blue(v) else 0 for v in crop.getdata()])
        mask=mask.filter(ImageFilter.MinFilter(5));pix=mask.load()
        remaining={(x,y) for y in range(mask.height) for x in range(mask.width) if pix[x,y]}
        pegs=[];widths=[]
        while remaining:
            seed=remaining.pop(); queue=[seed]; group=[seed]
            while queue:
                x,y=queue.pop()
                for n in ((x+1,y),(x-1,y),(x,y+1),(x,y-1)):
                    if n in remaining:remaining.remove(n);queue.append(n);group.append(n)
            if len(group)<50:continue
            xs=[x for x,y in group];ys=[y for x,y in group]
            width=max(xs)-min(xs)+1;height=max(ys)-min(ys)+1
            if not (0.65*width<=height<=1.15*width):continue
            pegs.append((x0+round((min(xs)+max(xs))/2),y0+round((min(ys)+max(ys))/2 - (width-height)/2)))
            widths.append(width+4)
        assert len(pegs)>=2,pegs
        pitch=statistics.median(widths)
        r=round(pitch*.32)
        def empty(pt):
            x,y=pt
            if not (x0+r<x<x1-r and y0+r<y<y1-r):return False
            c=first.getpixel(pt)
            return not is_blue(c) and c[0]-first.getpixel((x,y-r))[0]>15 and c[0]-first.getpixel((x,y+r))[0]>15
        choices=[]
        for a in pegs:
            for b in pegs:
                dx,dy=b[0]-a[0],b[1]-a[1]
                if not (abs(dx)>pitch*.5 or abs(dy)>pitch*.5):continue
                if any(min(abs(v),abs(abs(v)-pitch))>4 for v in (dx,dy)):continue
                c=(b[0]+dx,b[1]+dy)
                if empty(c):choices.append((a,b,c))
        assert choices,(pegs,pitch)
        points=sorted(choices)[0]
        check=lambda im:[is_blue(im.getpixel(pt)) for pt in points]
        assert check(first)==[True,True,False],check(first)
        a,b,c=points
        move(q,*a);button(q,True);motion(q,c[0]-a[0],c[1]-a[1]);button(q,False);move(q,10,40);time.sleep(1)
        second=snap(q,"after-move");assert check(second)==[False,False,True],check(second)
        move(q,380,174);button(q,True);button(q,False);move(q,10,40);time.sleep(1)
        third=snap(q,"after-undo");assert check(third)==[True,True,False],check(third)
        from PIL import ImageChops
        crop=(301,192,699,533)
        assert ImageChops.difference(first.crop(crop),third.crop(crop)).getbbox() is None
        move(q,318,118);button(q,True);button(q,False)
        wait("[PEG-E-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=after")
        wait("[PEG-E-STRICT] original application returned successfully on initial pthread")
        wait("[GUI-EXIT] app=peg-e kind=0 code=0");wait("gui_server: reaped client")
        snap(q,"after-close")
        if not args.trusted:assert '[VIRTIO-RNG] ready' not in read() and 'trusted=ready' not in read()
        (out/'receipt.json').write_text(json.dumps({'status':'PASS','entropy':entropy,'initial_stack':1048576,'guard':4096,'ordinary_initial_thread':True,'points':points,'before':check(first),'after_move':check(second),'after_undo':check(third),'pixel_exact_undo_crop':crop,'iso_sha256':sha(iso),'screenshots':{n:sha(out/(n+'.png')) for n in ('before','after-move','after-undo','after-close')},'serial_sha256':sha(serial)},indent=2)+'\n')
        print("PASS original Peg-E application move, exact Undo and actual native close")
    finally:
        q.quit()
    try:p.wait(timeout=5)
    except subprocess.TimeoutExpired:p.terminate();p.wait()
