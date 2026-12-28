from pathlib import Path
import sys,time,re,json,hashlib,subprocess,argparse,base64
from PIL import Image
ap=argparse.ArgumentParser();ap.add_argument('iso',type=Path);ap.add_argument('out',type=Path);ap.add_argument('--os',type=Path,required=True);ap.add_argument('--firmware',type=Path,required=True);ap.add_argument('--trusted',action='store_true');args=ap.parse_args()
iso=args.iso.resolve();out=args.out.resolve();fw=args.firmware.resolve()
sys.path.insert(0,str(args.os.resolve()/'tools')); from qemu_test import Qmp,build_qemu_command,trusted_entropy_arguments
assert hashlib.sha256(iso.read_bytes()).hexdigest()=="1322aab6b2a4254102198a1404b28390b1d5e37575fa41652736090082006914", "unqualified ISO"
out.mkdir(); serial=out/'serial.log'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read():
    s=serial.read_text(errors='replace') if serial.exists() else ''
    if any(m in s for m in ['[QT-PRINT] FAIL','[USER-FAULT]','[PANIC]','application failed:']):raise RuntimeError('guest failure')
    return s
def wait(mark,timeout=90):
    until=time.monotonic()+timeout
    while time.monotonic()<until:
        if mark in read() or (mark.startswith("[QT-PRINT-STRICT]") and mark in read().replace("\n[STDOUT] ","")):return
        time.sleep(.1)
    raise RuntimeError(f'missing {mark}')
extra=['-L',str(fw),'-nic','none','-smp','2'];extra=trusted_entropy_arguments(extra,'x86_64') if args.trusted else extra
command=build_qemu_command(iso,False,'tcg','1024',out/'qmp',serial,extra,qmp_transport='stdio')
with (out/'qemu-stderr.log').open('wb') as err:
    p=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err); q=Qmp(out/'qmp',reader=p.stdout,writer=p.stdin)
    try:
        q.connect(); entropy="trusted=ready source=virtio" if args.trusted else "trusted=not-ready source=none";wait(entropy)
        if args.trusted:wait("[VIRTIO-RNG] ready")
        wait("[QT-PRINT-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=before")
        wait("[QT-PRINT-STRICT] initial pthread unchanged; QThread::isMainThread=true")
        wait('[QT-PRINT] PASS'); wait("[QT-PRINT-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=after"); wait('[GUI-EXIT] app=qt_print_fixture kind=0 code=0'); wait('gui_server: reaped client')
        if not args.trusted:assert '[VIRTIO-RNG] ready' not in read() and 'trusted=ready' not in read()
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
        (out/'receipt.json').write_text(json.dumps({'status':'PASS','entropy':entropy,'initial_stack':1048576,'guard':4096,'ordinary_initial_thread':True,'pdf_size':size,'pdf_sha256':digest,'page_count':2,'pages':markers,'iso_sha256':sha(iso),'serial_sha256':sha(serial)},indent=2)+'\n')
        print('PASS native QPrinter PDF file with actual two pages, readback hash, independent text and raster checks; clean app Exit0/reaped')
    finally:
        q.quit()
    try:p.wait(timeout=5)
    except subprocess.TimeoutExpired:p.terminate();p.wait()
