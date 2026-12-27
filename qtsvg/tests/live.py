from pathlib import Path
import sys,time,re,json,hashlib,subprocess
from PIL import Image
root=Path(sys.argv[1]).resolve(); iso=Path(sys.argv[2]).resolve(); out=Path(sys.argv[3]).resolve(); fw=Path(sys.argv[4]).resolve()
sys.path.insert(0,str(root/'OS/tools')); from qemu_test import Qmp,build_qemu_command
out.mkdir(); serial=out/'serial.log'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read():
 s=serial.read_text(errors='replace') if serial.exists() else ''
 if any(m in s for m in ['[QT-SVG] FAIL','[USER-FAULT]','[PANIC]','application failed:']):raise RuntimeError('guest failure')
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
  q.connect(); wait('[QT-SVG] PASS real QSvgWidget exact pixels')
  m=re.search(r'\[QT-SVG\] mapped (-?\d+) (-?\d+) (\d+) (\d+)',read())
  x,y,w,h=map(int,m.groups()); assert (w,h)==(320,240)
  q.screendump(out/'svg.ppm'); image=Image.open(out/'svg.ppm').convert('RGB'); image.save(out/'svg.png')
  expected=[(10,10,(32,64,96)),(80,80,(234,96,60)),(230,90,(20,200,150)),(160,190,(243,189,53))]
  for dx,dy,color in expected:
   actual=image.getpixel((x+dx,y+dy)); assert actual==color,(actual,color,x,y,dx,dy)
  wait('[GUI-EXIT] app=qt_svg_fixture kind=0 code=0'); wait('gui_server: reaped client')
  (out/'receipt.json').write_text(json.dumps({'status':'PASS','extent':[x,y,w,h],'pixels':expected,'iso_sha256':sha(iso),'screenshot_sha256':sha(out/'svg.png'),'serial_sha256':sha(serial)},indent=2)+'\n')
  print('PASS genuine native SVG image plugin, Qt renderer, mapped QSvgWidget, screenshot pixels and ordinary exit')
 finally:
  q.quit()
  try:p.wait(timeout=5)
  except subprocess.TimeoutExpired:p.terminate();p.wait()
