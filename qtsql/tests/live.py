from pathlib import Path
import sys,time,json,subprocess,hashlib
root=Path(sys.argv[1]).resolve(); iso=Path(sys.argv[2]).resolve(); out=Path(sys.argv[3]).resolve(); fw=Path(sys.argv[4]).resolve()
sys.path.insert(0,str(root/'OS/tools')); from qemu_test import Qmp,build_qemu_command
out.mkdir(); serial=out/'serial.log'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read():
 s=serial.read_text(errors='replace') if serial.exists() else ''
 if any(m in s for m in ['[QT-SQL] FAIL','[USER-FAULT]','[PANIC]']):raise RuntimeError('guest failure')
 return s
def wait(mark,timeout=80):
 until=time.monotonic()+timeout
 while time.monotonic()<until:
  if mark in read():return
  time.sleep(.1)
 raise RuntimeError(f'missing {mark}')
command=build_qemu_command(iso,False,'tcg','1024',out/'qmp',serial,['-L',str(fw),'-smp','2','-nic','none'],qmp_transport='stdio')
with (out/'qemu-stderr.log').open('wb') as err:
 p=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err);q=Qmp(out/'qmp',reader=p.stdout,writer=p.stdin)
 try:
  q.connect()
  wait('[QT-SQL] PASS QSQLITE 3.55.0 memory, prepared binds, commit, rollback, exact UTF8/blob, integrity, model, close')
  wait('[GUI-EXIT] app=qt_sql_fixture kind=0 code=0')
  (out/'receipt.json').write_text(json.dumps({'status':'PASS','iso_sha256':sha(iso),'serial_sha256':sha(serial)},indent=2)+'\n')
  print('PASS native QSQLITE 3.55.0 memory and QtSql query model, exact rows, transaction and close')
 finally:
  q.quit()
  try:p.wait(timeout=5)
  except subprocess.TimeoutExpired:p.terminate();p.wait()
