#!/usr/bin/env python3
from pathlib import Path
import sys,time,json,subprocess,hashlib,argparse,re
ap=argparse.ArgumentParser();ap.add_argument('iso',type=Path);ap.add_argument('out',type=Path);ap.add_argument('--os',type=Path,required=True);ap.add_argument('--firmware',type=Path,required=True);ap.add_argument('--trusted',action='store_true');a=ap.parse_args()
sys.path.insert(0,str(a.os.resolve()/'tools'));from qemu_test import Qmp,build_qemu_command,trusted_entropy_arguments
out=a.out.resolve();out.mkdir();serial=out/'serial.log';args=['-L',str(a.firmware.resolve()),'-smp','2','-nic','none'];args=trusted_entropy_arguments(args,'x86_64') if a.trusted else args
cmd=build_qemu_command(a.iso.resolve(),False,'tcg','1024',out/'qmp',serial,args,qmp_transport='stdio')
def sha(x):return hashlib.sha256(x.read_bytes()).hexdigest()
def read():
 s=serial.read_text(errors='replace') if serial.exists() else ''
 if '[PANIC]' in s or '[USER-FAULT]' in s:raise RuntimeError('unexpected guest fault')
 return s
def wait(mark,timeout=80):
 until=time.monotonic()+timeout
 while time.monotonic()<until:
  if mark in read():return
  time.sleep(.1)
 raise RuntimeError(f'missing native marker: {mark}')
with (out/'qemu-stderr.log').open('wb') as err:
 p=subprocess.Popen(cmd,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err);q=Qmp(out/'qmp',reader=p.stdout,writer=p.stdin)
 try:
  q.connect();entropy='trusted=ready source=virtio' if a.trusted else 'trusted=not-ready source=none';wait(entropy)
  if a.trusted:wait('[VIRTIO-RNG] ready')
  if a.trusted:
   wait('[QT-STRICT-RANDOM] requesting 129 words from native system entropy');wait('[QT-STRICT-RANDOM] complete native system entropy request');wait('[GUI-EXIT] app=qt_random_strict kind=0 code=0')
  else:
   wait('QRandomGenerator: native entropy unavailable; terminating.')
   wait('[GUI-EXIT] app=qt_random_strict kind=');text=read();m=re.search(r'\[GUI-EXIT\] app=qt_random_strict kind=(\d+) code=(-?\d+)',text);assert m and m.group(1)=='6' and m.group(2)=='-6' and '[QT-STRICT-RANDOM] complete' not in text, 'unexpected termination without provider'
  wait('clients=0 (spawn slot freed)')
 finally:
  q.quit()
  try:p.wait(timeout=5)
  except subprocess.TimeoutExpired:p.terminate();p.wait()
text=read();m=re.search(r'\[GUI-EXIT\] app=qt_random_strict kind=(\d+) code=(-?\d+)',text);assert m
j={'status':'PASS ordinary trusted random request' if a.trusted else 'PASS explicit refusal without trusted entropy','trusted_entropy_lane':a.trusted,'entropy':entropy,'exit_kind':int(m.group(1)),'exit_code':int(m.group(2)),'random_values_recorded':False,'fixture_main_reached':'[QT-STRICT-RANDOM] requesting' in text,'iso_sha256':sha(a.iso),'serial_sha256':sha(serial),'serial_bytes':serial.stat().st_size};(out/'receipt.json').write_text(json.dumps(j,indent=2)+'\n');print(json.dumps(j,indent=2))
