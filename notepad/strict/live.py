from pathlib import Path
import sys,time,re,json,hashlib,subprocess,argparse
from PIL import Image
ap=argparse.ArgumentParser();ap.add_argument('iso',type=Path);ap.add_argument('out',type=Path);ap.add_argument('--os',type=Path,required=True);ap.add_argument('--firmware',type=Path,required=True);ap.add_argument('--trusted',action='store_true');ap.add_argument('--expected-iso-sha256',default='2dd2af6d3fe2dd3942abd40f30f51b3b2dd14bbffbfbbb26310cc2aa8c49dc0c');args=ap.parse_args()
iso=args.iso.resolve();out=args.out.resolve();fw=args.firmware.resolve()
sys.path.insert(0,str(args.os.resolve()/'tools')); from qemu_test import Qmp,build_qemu_command,trusted_entropy_arguments
assert hashlib.sha256(iso.read_bytes()).hexdigest()==args.expected_iso_sha256, "unqualified ISO"
out.mkdir(); serial=out/'serial.log'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read():
    s=serial.read_text(errors='replace') if serial.exists() else ''
    if any(m in s for m in ['[NOTEPAD] FAIL','[USER-FAULT]','[PANIC]','application failed:']):raise RuntimeError('guest failure')
    return s
def wait(mark,timeout=90):
    until=time.monotonic()+timeout
    while time.monotonic()<until:
        if mark in read() or (mark.startswith("[NOTEPAD-STRICT]") and mark in read().replace("\n[STDOUT] ","")):return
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
def click(q,x,y):
    move(q,x,y);button(q,True);button(q,False)
def key(q,*keys):
    q.send_key(list(keys),90);time.sleep(.32)
def type_text(q,value):
    names={'/':'slash','-':'minus','.':'dot',' ':'spc'}
    for ch in value:key(q,names.get(ch,ch))
def ocr(im,name,crop):
    p=out/(name+'-ocr.png');im.crop(crop).resize((2*(crop[2]-crop[0]),2*(crop[3]-crop[1]))).save(p)
    v=subprocess.check_output(['tesseract',str(p),'stdout','--psm','6'],text=True,stderr=subprocess.DEVNULL).strip()
    (out/(name+'-ocr.txt')).write_text(v+'\n');return v
extra=['-L',str(fw),'-nic','none','-smp','2'];extra=trusted_entropy_arguments(extra,'x86_64') if args.trusted else extra
command=build_qemu_command(iso,False,'tcg','1024',out/'qmp',serial,extra,qmp_transport='stdio')
with (out/'qemu-stderr.log').open('wb') as err:
    p=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err); q=Qmp(out/'qmp',reader=p.stdout,writer=p.stdin)
    try:
        q.connect();entropy="trusted=ready source=virtio" if args.trusted else "trusted=not-ready source=none";wait(entropy)
        if args.trusted:wait("[VIRTIO-RNG] ready")
        wait("[NOTEPAD-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=before")
        wait("[GUI-PRESENT] app=notepad");wait("gui_server: desktop ready");time.sleep(2)
        snap(q,'before')
        click(q,358,174);time.sleep(2);snap(q,'open-dialog')
        click(q,500,483);type_text(q,'/assets/notepad-test.txt');move(q,10,40);time.sleep(.8);entered=snap(q,'path-entered');ocr(entered,'path-entered',(405,474,833,497));key(q,'ret');time.sleep(2)
        move(q,10,40);opened=snap(q,'file-opened')
        crop=(305,197,840,289);expected="DUNIT NATIVE TEXT FILE\nAlpha beta gamma\nOriginal line 42"
        original=ocr(opened,'file-opened',crop)
        assert expected in original,repr(original)
        click(q,340,250);key(q,'ctrl','end');type_text(q,'native edit ok');move(q,10,40);time.sleep(1)
        edited=snap(q,'text-edited');edited_text=ocr(edited,'text-edited',crop);assert 'native edit ok' in edited_text,repr(edited_text)
        click(q,580,174);move(q,10,40);time.sleep(1)
        undone=snap(q,'text-undo');undo_text=ocr(undone,'text-undo',crop)
        assert expected in undo_text and 'native edit ok' not in undo_text,repr(undo_text)
        click(q,318,118)
        wait("[NOTEPAD-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=after")
        wait("[NOTEPAD-STRICT] original application returned successfully on initial pthread")
        wait("[GUI-EXIT] app=notepad kind=0 code=0");wait("gui_server: reaped client")
        snap(q,'closed')
        if not args.trusted:assert '[VIRTIO-RNG] ready' not in read() and 'trusted=ready' not in read()
        (out/'receipt.json').write_text(json.dumps({'status':'PASS','entropy':entropy,'initial_stack':1048576,'guard':4096,'ordinary_initial_thread':True,'original_text':original,'edited_text':edited_text,'undo_text':undo_text,'iso_sha256':sha(iso),'screenshots':{n:sha(out/(n+'.png')) for n in ('before','open-dialog','path-entered','file-opened','text-edited','text-undo','closed')},'serial_sha256':sha(serial)},indent=2)+'\n')
        print("PASS original native Notepad actual modal Open, edit, Undo and red close")
    finally:
        q.quit()
    try:p.wait(timeout=5)
    except subprocess.TimeoutExpired:p.terminate();p.wait()
