from pathlib import Path
import sys, time, re, json, hashlib, subprocess, base64
from PIL import Image
root=Path(sys.argv[1]).resolve(); iso=Path(sys.argv[2]).resolve(); out=Path(sys.argv[3]).resolve(); fw=Path(sys.argv[4]).resolve()
sys.path.insert(0,str(root/'OS/tools')); from qemu_test import Qmp,build_qemu_command
out.mkdir(); serial=out/'serial.log'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read():
    s=serial.read_text(errors='replace') if serial.exists() else ''
    if any(m in s for m in ['[QT-PRINT] FAIL','[USER-FAULT]','[PANIC]','application failed:']):raise RuntimeError('guest failure')
    return s
def wait(mark,timeout=90):
    until=time.monotonic()+timeout
    while time.monotonic()<until:
        if mark in read():return
        time.sleep(.1)
    raise RuntimeError(f'missing {mark}')
command=build_qemu_command(iso,False,'tcg','1024',out/'qmp',serial,['-L',str(fw),'-nic','none','-smp','2'],qmp_transport='stdio')
with (out/'qemu-stderr.log').open('wb') as err:
    p=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err); q=Qmp(out/'qmp',reader=p.stdout,writer=p.stdin)
    try:
        q.connect(); wait('[QT-PRINT] PASS'); wait('[GUI-EXIT] app=qt_print_fixture kind=0 code=0'); wait('gui_server: reaped client')
        s=read(); m=re.search(r'\[QT-PRINT\] PASS (\d+) (\d+) ([0-9a-f]{64}) clean file',s)
        assert m,m; size,count,digest=int(m[1]),int(m[2]),m[3]
        chunks=re.findall(r'\[QT-PRINT\] CHUNK (\d+) ([A-Za-z0-9+/=]+)',s)
        assert [int(i) for i,_ in chunks]==list(range(count))
        data=b''.join(base64.b64decode(b,validate=True) for _,b in chunks)
        assert len(data)==size and hashlib.sha256(data).hexdigest()==digest
        pdf=out/'native.pdf'; pdf.write_bytes(data)
        info=subprocess.check_output(['pdfinfo',str(pdf)],text=True)
        assert re.search(r'^Pages:\s+2$',info,re.M)
        assert re.search(r'^Page size:\s+595(?:\.\d+)? x 842(?:\.\d+)? pts \(A4\)$',info,re.M),info
        markers=[]
        for page,word,color in [(1,'ONE',(215,39,48)),(2,'TWO',(32,87,211))]:
            text=subprocess.check_output(['pdftotext','-f',str(page),'-l',str(page),str(pdf),'-'],text=True)
            assert f'DUNIT PRINT PAGE {word}' in text,text
            other='TWO' if word=='ONE' else 'ONE'
            assert f'DUNIT PRINT PAGE {other}' not in text
            prefix=out/f'page-{page}'; subprocess.run(['pdftoppm','-f',str(page),'-l',str(page),'-singlefile','-r','72','-png',str(pdf),str(prefix)],check=True)
            image=Image.open(prefix.with_suffix('.png')).convert('RGB'); observed=image.getpixel((180,140))
            assert all(abs(a-b)<=1 for a,b in zip(observed,color)),(observed,color)
            markers.append({'page':page,'text':f'DUNIT PRINT PAGE {word}','pixel':[180,140],'rgb':observed,'raster_extent':image.size})
        (out/'pdfinfo.txt').write_text(info)
        (out/'receipt.json').write_text(json.dumps({'status':'PASS','pdf_size':size,'pdf_sha256':digest,'page_count':2,'pages':markers,'iso_sha256':sha(iso),'serial_sha256':sha(serial)},indent=2)+'\n')
        print('PASS native QPrinter PDF file with actual two pages, readback hash, independent text and raster checks; clean app Exit0/reaped')
    finally:
        q.quit()
    try:p.wait(timeout=5)
    except subprocess.TimeoutExpired:p.terminate();p.wait()
