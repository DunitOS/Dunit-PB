from pathlib import Path
import sys,time,re,json,hashlib,subprocess
from PIL import Image
root=Path(sys.argv[1]).resolve(); iso=Path(sys.argv[2]).resolve(); out=Path(sys.argv[3]).resolve(); fw=Path(sys.argv[4]).resolve()
sys.path.insert(0,str(root/'OS/tools')); from qemu_test import Qmp,build_qemu_command
out.mkdir(); serial=out/'serial.log'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read():
    s=serial.read_text(errors='replace') if serial.exists() else ''
    if any(m in s for m in ['[QT-QUICK] FAIL','[USER-FAULT]','[PANIC]','application failed:']):raise RuntimeError('guest failure')
    return s
def wait(mark,timeout=90):
    until=time.monotonic()+timeout
    while time.monotonic()<until:
        if mark in read():return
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
def snap(q,name,x,y,clicked):
    q.screendump(out/(name+'.ppm'))
    image=Image.open(out/(name+'.ppm')).convert('RGB'); image.save(out/(name+'.png'))
    pixels=[(10,10,(32,48,64)),(80,60,(230,68,102)),(220,70,(49,203,120) if clicked else (39,107,217)),(160,170,(240,191,56))]
    # sample (220,70) is offset from actual mouse click to avoid cursor overlay
    for dx,dy,color in pixels:
        actual=image.getpixel((x+dx,y+dy)); assert actual==color,(actual,color,x,y,dx,dy)
    return pixels
command=build_qemu_command(iso,False,'tcg','1024',out/'qmp',serial,['-L',str(fw),'-nic','none','-smp','2'],qmp_transport='stdio')
with (out/'qemu-stderr.log').open('wb') as err:
    p=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err); q=Qmp(out/'qmp',reader=p.stdout,writer=p.stdin)
    try:
        q.connect(); wait("[QT-QUICK] initial window readback exact"); wait("[QT-QUICK] initial real software renderer frame")
        m=re.search(r'\[QT-QUICK\] mapped (-?\d+) (-?\d+) (\d+) (\d+)',read())
        x,y,w,h=map(int,m.groups()); assert (w,h)==(320,240)
        time.sleep(.7); first=snap(q,'initial',x,y,False)
        click=(x+185,y+43);move(q,*click);button(q,True);button(q,False)
        wait('[QT-QUICK] PASS real MouseArea input reactive color and software frame')
        wait("[QT-QUICK] updated window readback exact; retained original exact")
        second=snap(q,'clicked',x,y,True)
        wait('[QT-QUICK] native GUI worker joined cleanly')
        wait('[GUI-EXIT] app=qt_quick_fixture kind=0 code=0'); wait('gui_server: reaped client')
        (out/'receipt.json').write_text(json.dumps({'status':'PASS','extent':[x,y,w,h],'initial':first,'clicked':second,'click':click,'iso_sha256':sha(iso),'initial_screenshot_sha256':sha(out/'initial.png'),'clicked_screenshot_sha256':sha(out/'clicked.png'),'serial_sha256':sha(serial)},indent=2)+'\n')
        print('PASS genuine QtQuick software scene, exact framebuffer colors, real MouseArea click, reactive repaint and clean native exit')
    finally:
        q.quit()
    try:p.wait(timeout=5)
    except subprocess.TimeoutExpired:p.terminate();p.wait()
