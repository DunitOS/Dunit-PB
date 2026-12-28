from pathlib import Path
import sys,time,re,json,hashlib,subprocess,argparse
from PIL import Image
ap=argparse.ArgumentParser();ap.add_argument('iso',type=Path);ap.add_argument('out',type=Path);ap.add_argument('--os',type=Path,required=True);ap.add_argument('--firmware',type=Path,required=True);ap.add_argument('--trusted',action='store_true');args=ap.parse_args()
iso=args.iso.resolve();out=args.out.resolve();fw=args.firmware.resolve()
sys.path.insert(0,str(args.os.resolve()/'tools')); from qemu_test import Qmp,build_qemu_command,trusted_entropy_arguments
assert hashlib.sha256(iso.read_bytes()).hexdigest()=="da7579d2ed53b8d4270b36f92ffea83718aadb57d8f15a873243eb91c864b576", "unqualified ISO"
out.mkdir(); serial=out/'serial.log'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read():
    s=serial.read_text(errors='replace') if serial.exists() else ''
    if any(m in s for m in ['[QT-SVG] FAIL','[USER-FAULT]','[PANIC]','application failed:']):raise RuntimeError('guest failure')
    return s
def wait(mark,timeout=90):
    until=time.monotonic()+timeout
    while time.monotonic()<until:
        if mark in read() or (mark.startswith("[QT-SVG-STRICT]") and mark in read().replace("\n[STDOUT] ","")):return
        time.sleep(.1)
    raise RuntimeError(f'missing {mark}')
extra=['-L',str(fw),'-nic','none','-smp','2'];extra=trusted_entropy_arguments(extra,'x86_64') if args.trusted else extra
command=build_qemu_command(iso,False,'tcg','1024',out/'qmp',serial,extra,qmp_transport='stdio')
with (out/'qemu-stderr.log').open('wb') as err:
 p=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err); q=Qmp(out/'qmp',reader=p.stdout,writer=p.stdin)
 try:
  q.connect(); entropy="trusted=ready source=virtio" if args.trusted else "trusted=not-ready source=none";wait(entropy)
  if args.trusted:wait("[VIRTIO-RNG] ready")
  wait("[QT-SVG-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=before")
  wait("[QT-SVG-STRICT] initial pthread unchanged; QThread::isMainThread=true")
  wait('[QT-SVG] PASS real QSvgWidget exact pixels')
  m=re.search(r'\[QT-SVG\] mapped (-?\d+) (-?\d+) (\d+) (\d+)',read())
  x,y,w,h=map(int,m.groups()); assert (w,h)==(320,240)
  q.screendump(out/'svg.ppm'); image=Image.open(out/'svg.ppm').convert('RGB'); image.save(out/'svg.png')
  expected=[(10,10,(32,64,96)),(80,80,(234,96,60)),(230,90,(20,200,150)),(160,190,(243,189,53))]
  for dx,dy,color in expected:
   actual=image.getpixel((x+dx,y+dy)); assert actual==color,(actual,color,x,y,dx,dy)
  wait('[QT-SVG-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=after'); wait('[GUI-EXIT] app=qt_svg_fixture kind=0 code=0'); wait('gui_server: reaped client')
  if not args.trusted:assert '[VIRTIO-RNG] ready' not in read() and 'trusted=ready' not in read()
  (out/'receipt.json').write_text(json.dumps({'status':'PASS','entropy':entropy,'initial_stack':1048576,'guard':4096,'ordinary_initial_thread':True,'extent':[x,y,w,h],'pixels':expected,'iso_sha256':sha(iso),'screenshot_sha256':sha(out/'svg.png'),'serial_sha256':sha(serial)},indent=2)+'\n')
  print('PASS genuine native SVG image plugin, Qt renderer, mapped QSvgWidget, screenshot pixels and ordinary exit')
 finally:
  q.quit()
  try:p.wait(timeout=5)
  except subprocess.TimeoutExpired:p.terminate();p.wait()
