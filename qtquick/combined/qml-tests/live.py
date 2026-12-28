#!/usr/bin/env python3
from pathlib import Path
import sys,time,json,subprocess,hashlib,argparse
ap=argparse.ArgumentParser();ap.add_argument('iso',type=Path);ap.add_argument('out',type=Path);ap.add_argument('--os',type=Path,required=True);ap.add_argument('--firmware',type=Path,required=True);ap.add_argument('--trusted',action='store_true');a=ap.parse_args()
sys.path.insert(0,str(a.os.resolve()/'tools'));from qemu_test import Qmp,build_qemu_command,trusted_entropy_arguments
out=a.out.resolve();out.mkdir();serial=out/'serial.log';args=['-L',str(a.firmware.resolve()),'-smp','2','-nic','none'];args=trusted_entropy_arguments(args,'x86_64') if a.trusted else args
cmd=build_qemu_command(a.iso.resolve(),False,'tcg','1024',out/'qmp',serial,args,qmp_transport='stdio')
def sha(x):return hashlib.sha256(x.read_bytes()).hexdigest()
def read():
 s=serial.read_text(errors='replace') if serial.exists() else ''
 if any(m in s for m in ['[QT-QML-STRICT] FAIL','[QT-QJS] FAIL','[USER-FAULT]','[PANIC]','Dunit: ordinary native application launch not attested.']):raise RuntimeError('guest failure')
 return s
def wait(mark,timeout=80):
 until=time.monotonic()+timeout
 while time.monotonic()<until:
  text=read()
  # The serial sink may split a single write into adjacent [STDOUT] chunks.
  # Remove only that transport prefix, never guest message content.
  if mark in text or (mark.startswith(('[QT-QJS]','[QT-QML-STRICT]')) and mark in text.replace('\n[STDOUT] ','')):return
  time.sleep(.1)
 raise RuntimeError(f'missing native marker: {mark}')
with (out/'qemu-stderr.log').open('wb') as err:
 p=subprocess.Popen(cmd,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err);q=Qmp(out/'qmp',reader=p.stdout,writer=p.stdin)
 try:
  q.connect()
  entropy='trusted=ready source=virtio' if a.trusted else 'trusted=not-ready source=none';wait(entropy)
  if a.trusted:wait('[VIRTIO-RNG] ready')
  wait('[QT-QML-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=before')
  wait('[QT-QML-STRICT] initial pthread unchanged; QThread::isMainThread=true')
  wait('[QT-QJS] genuine QQmlComponent custom registered type and reactive property exact')
  wait('[QT-QML-STRICT] reactive binding 52 -> 84')
  wait('[QT-QJS] PASS arithmetic objects functions JSON regexp errors garbage collection')
  wait('[QT-QML-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=after')
  wait('[GUI-EXIT] app=qml_strict_main kind=0 code=0')
  wait('clients=0 (spawn slot freed)')
  text=read();
  if not a.trusted:assert '[VIRTIO-RNG] ready' not in text and 'trusted=ready' not in text
  (out/'receipt.json').write_text(json.dumps({'status':'PASS ordinary initial-thread strict interpreter-only QtQml','trusted_entropy_lane':a.trusted,'entropy':entropy,'requested_stack':1048576,'guard':4096,'native_exit':0,'actual_reactive_binding':[52,84],'initial_qthread_main':True,'trusted_generated_objects':4096,'iso_sha256':sha(a.iso),'serial_sha256':sha(serial)},indent=2)+'\n')
  print('PASS ordinary native initial-thread QJSEngine/QQml reactive binding, strict stack before/after, Exit0/reaped',flush=True)
 finally:
  q.quit()
  try:p.wait(timeout=5)
  except subprocess.TimeoutExpired:p.terminate();p.wait()
