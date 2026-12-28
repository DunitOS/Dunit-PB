#!/usr/bin/env python3
from pathlib import Path
import sys,time,json,subprocess,hashlib,argparse
ap=argparse.ArgumentParser();ap.add_argument('iso',type=Path);ap.add_argument('out',type=Path);ap.add_argument('--os',type=Path,required=True);ap.add_argument('--firmware',type=Path,required=True);ap.add_argument('--trusted',action='store_true');args=ap.parse_args()
iso=args.iso.resolve();out=args.out.resolve();fw=args.firmware.resolve()
sys.path.insert(0,str(args.os.resolve()/'tools'));from qemu_test import Qmp,build_qemu_command,trusted_entropy_arguments
out.mkdir();serial=out/'serial.log'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read():
 s=serial.read_text(errors='replace') if serial.exists() else ''
 if any(m in s for m in ['[QT-XML] FAIL','[QT-SQL] FAIL','[USER-FAULT]','[PANIC]','application failed:']):raise RuntimeError('guest failure')
 return s

def wait(mark,timeout=80):
 until=time.monotonic()+timeout
 while time.monotonic()<until:
  s=read()
  if mark in s or (mark.startswith('[QT-DATA-STRICT]') and mark in s.replace('\n[STDOUT] ','')):return
  time.sleep(.1)
 raise RuntimeError(f'missing {mark}')
extra=['-L',str(fw),'-smp','2','-nic','none'];extra=trusted_entropy_arguments(extra,'x86_64') if args.trusted else extra
command=build_qemu_command(iso,False,'tcg','1024',out/'qmp',serial,extra,qmp_transport='stdio')
with (out/'qemu-stderr.log').open('wb') as err:
 p=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err);q=Qmp(out/'qmp',reader=p.stdout,writer=p.stdin)
 try:
  q.connect();entropy='trusted=ready source=virtio' if args.trusted else 'trusted=not-ready source=none';wait(entropy)
  if args.trusted:wait('[VIRTIO-RNG] ready')
  wait('[QT-DATA-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=before')
  wait('[QT-XML] PASS generated DOM parse, UTF8, exact mutation and serialization, roundtrip')
  wait('[QT-SQL] PASS QSQLITE 3.55.0 memory, prepared binds, commit, rollback, exact UTF8/blob, integrity, model, close')
  wait('[QT-DATA-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=after')
  wait('[QT-DATA-STRICT] both module fixtures passed on the ordinary initial main thread')
  wait('[GUI-EXIT] app=qt_data_fixture kind=0 code=0');wait('gui_server: reaped client')
  if not args.trusted:assert '[VIRTIO-RNG] ready' not in read() and 'trusted=ready' not in read()
  (out/'receipt.json').write_text(json.dumps({'status':'PASS','entropy':entropy,'initial_stack':1048576,'guard':4096,'ordinary_initial_thread':True,'xml_exact_bytes_roundtrip':True,'qsqlite_memory_3_55_0':True,'sqlite_prepared_utf8_blob_commit_rollback_model':True,'iso_sha256':sha(iso),'serial_sha256':sha(serial)},indent=2)+'\n')
  print('PASS native QtXml exact DOM and QSQLite in-memory transactions/model, ordinary main and Exit0/reaped')
 finally:
  q.quit()
 try:p.wait(timeout=5)
 except subprocess.TimeoutExpired:p.terminate();p.wait()
