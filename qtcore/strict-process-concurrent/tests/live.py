#!/usr/bin/env python3
from pathlib import Path
import sys,time,json,subprocess,hashlib,argparse
ap=argparse.ArgumentParser();ap.add_argument('iso',type=Path);ap.add_argument('out',type=Path);ap.add_argument('--os',type=Path,required=True);ap.add_argument('--firmware',type=Path,required=True);ap.add_argument('--mode',choices=('process','concurrent'),required=True);a=ap.parse_args()
sys.path.insert(0,str(a.os.resolve()/'tools'));from qemu_test import Qmp,build_qemu_command,trusted_entropy_arguments
out=a.out.resolve();out.mkdir();serial=out/'serial.log';args=trusted_entropy_arguments(['-L',str(a.firmware.resolve()),'-smp','2','-nic','none'],'x86_64');cmd=build_qemu_command(a.iso.resolve(),False,'tcg','1024',out/'qmp',serial,args,qmp_transport='stdio')
def sha(x):return hashlib.sha256(x.read_bytes()).hexdigest()
def read():
 s=serial.read_text(errors='replace') if serial.exists() else ''
 if any(n in s for n in ('[QPROCESS-NATIVE] FAIL','[QT-CONCURRENT] FAIL','[QTCORE-STRICT] FAIL','[USER-FAULT]','[PANIC]')):raise RuntimeError('guest failure')
 return s
def wait(mark,t=90):
 until=time.monotonic()+t
 while time.monotonic()<until:
  s=read()
  if mark in s or mark in s.replace('\n[STDOUT] ',''):return
  time.sleep(.1)
 raise RuntimeError('missing native marker '+mark)
markers={'process':['[QPROCESS-NATIVE] stream PASS stdout=70001 stderr=66003','[QPROCESS-NATIVE] immediate PASS output exact exit=7','[QPROCESS-NATIVE] restart positive PASS wide exit=256 POSIX exit=0','[QPROCESS-NATIVE] restart negative PASS wide exit=-1 POSIX exit=255','[QPROCESS-NATIVE] missing PASS actual FailedToStart','[QPROCESS-NATIVE] blocking PASS actual timeout and complete outputs','[QPROCESS-NATIVE] detached unsupported PASS','[QPROCESS-NATIVE] PASS managed local QProcess','[GUI-EXIT] app=qprocess_parent kind=0 code=0'],'concurrent':['[QT-CONCURRENT] PASS actual two native workers, 64 mapped and ordered-reduced values sum=14432, run=151, pool joined','[GUI-EXIT] app=qt_concurrent_fixture kind=0 code=0']}[a.mode]
with (out/'qemu-stderr.log').open('wb') as err:
 p=subprocess.Popen(cmd,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err);q=Qmp(out/'qmp',reader=p.stdout,writer=p.stdin)
 try:
  q.connect();wait('trusted=ready source=virtio');wait('[VIRTIO-RNG] ready');wait('[QTCORE-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=before')
  for m in markers:wait(m)
  wait('[QTCORE-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=after');wait('clients=0 (spawn slot freed)')
 finally:
  q.quit()
  try:p.wait(timeout=5)
  except subprocess.TimeoutExpired:p.terminate();p.wait()
j={'status':'PASS','mode':a.mode,'entropy':'trusted=ready source=virtio','requested_stack':1048576,'guard':4096,'native_markers':markers,'iso_sha256':sha(a.iso),'serial_sha256':sha(serial),'serial_bytes':serial.stat().st_size};(out/'receipt.json').write_text(json.dumps(j,indent=2)+'\n');print(json.dumps(j,indent=2))
