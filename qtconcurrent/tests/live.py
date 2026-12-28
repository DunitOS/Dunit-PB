#!/usr/bin/env python3
from pathlib import Path
import sys,time,json,subprocess,hashlib
root,iso,out,fw=map(lambda arg:Path(arg).resolve(),sys.argv[1:5]); lane=sys.argv[5]
sys.path.insert(0,str(root/'tools'))
from qemu_test import Qmp,build_qemu_command
out.mkdir(); serial=out/'serial.log'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
markers={
'concurrent':['[QT-CONCURRENT] PASS actual two native workers, 64 mapped and ordered-reduced values sum=14432, run=151, pool joined','[GUI-EXIT] app=qt_concurrent_fixture kind=0 code=0'],
'core':['[QTCORE-NATIVE] Qt=6.12.1','UTF8=24 UTF16=16 UCS4=15; QString uppercase/UTF roundtrip and binary QByteArray exact','[QTCORE-NATIVE] QString decimal=1.25 and bundled classic ASCII number tokens exact','[QTCORE-NATIVE] QCoreApplication actual queued callback=1 timer=1 event loop exit=0','[GUI-EXIT] app=qtcore_app kind=0 code=0']
}[lane]
def read():
 s=serial.read_text(errors='replace') if serial.exists() else ''
 if any(m in s for m in ['[QT-CONCURRENT] FAIL','[USER-FAULT]','[PANIC]','application failed:']):raise RuntimeError('guest failure')
 return s
def wait(mark,timeout=125):
 until=time.monotonic()+timeout
 while time.monotonic()<until:
  if mark in read():return
  time.sleep(.15)
 raise RuntimeError(f'missing {mark}')
command=build_qemu_command(iso,False,'tcg','1024',out/'qmp',serial,['-L',str(fw),'-smp','2','-nic','none'],qmp_transport='stdio')
with (out/'qemu-stderr.log').open('wb') as err:
 p=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err);q=Qmp(out/'qmp',reader=p.stdout,writer=p.stdin)
 try:
  q.connect()
  for mark in markers:wait(mark)
  wait('gui_server: reaped client')
  (out/'receipt.json').write_text(json.dumps({'status':'PASS','lane':lane,'native_markers':markers,'iso_sha256':sha(iso),'serial_sha256':sha(serial)},indent=2)+'\n')
  print('PASS',lane)
 finally:
  q.quit()
  try:p.wait(timeout=5)
  except subprocess.TimeoutExpired:p.terminate();p.wait()
