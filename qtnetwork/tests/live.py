from pathlib import Path
import sys,time,json,subprocess,hashlib
root=Path(sys.argv[1]).resolve(); iso=Path(sys.argv[2]).resolve(); out=Path(sys.argv[3]).resolve(); fw=Path(sys.argv[4]).resolve()
sys.path.insert(0,str(root/'OS/tools')); from qemu_test import Qmp,build_qemu_command,network_peer_arguments
from net_http_transport import NetHttpPeer
class Peer(NetHttpPeer):
 def __init__(self,out):super().__init__(out);self.requests=[]
 def _exchange(self,connection):
  try:super()._exchange(connection)
  except ValueError as exc:
   # Stock framed peer reports missing prefix when stop() shuts down an
   # otherwise idle socket. Only the requested post-success cancellation
   # is expected; malformed or truncated frames still fail.
   if not (self._stop.is_set() and self.requests==["/qt-tcp","/qt-http"] and str(exc)=="missing Ethernet length prefix"):raise
 def _handle_request(self,method,path,body):
  if (method,path,body)!=("GET",("/qt-tcp","/qt-http")[len(self.requests)],b""):
   raise ValueError(f"unexpected ordinary HTTP request: {method} {path}")
  self.requests.append(path)
  data={"/qt-tcp":b"qt-native-tcp-fixture","/qt-http":b"qt-native-http-fixture"}[path]
  return f"HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: {len(data)}\r\n\r\n".encode()+data,True
 def _finish_exchange(self):
  if self.requests!=["/qt-tcp","/qt-http"]:self.errors.append(f"missing ordinary requests: {self.requests}")
  return {"requests":self.requests}
out.mkdir(); serial=out/'serial.log'; peer=Peer(out); peer.start()
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read():
 s=serial.read_text(errors='replace') if serial.exists() else ''
 if any(m in s for m in ['[QT-NET] FAIL','[USER-FAULT]','[PANIC]','network grant failed']):raise RuntimeError('guest failure')
 if peer.errors:raise RuntimeError(f'peer failure: {peer.errors}')
 return s
def wait(mark,timeout=100):
 until=time.monotonic()+timeout
 while time.monotonic()<until:
  if mark in read():return
  time.sleep(.1)
 raise RuntimeError(f'missing {mark}')
command=build_qemu_command(iso,False,'tcg','1024',out/'qmp',serial,['-L',str(fw),'-smp','2',*network_peer_arguments('e1000',(peer.endpoint,))],qmp_transport='stdio')
with (out/'qemu-stderr.log').open('wb') as err:
 p=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err); q=Qmp(out/'qmp',reader=p.stdout,writer=p.stdin)
 try:
  q.connect()
  wait('[QT-NET] exact numeric IPv4 QTcpSocket HTTP response')
  wait('[QT-NET] PASS exact QNetworkAccessManager HTTP/1.1 response')
  wait('qt-network-test: exited cleanly (code 0)')
  result=peer.stop(); assert result['ok'],result
  (out/'receipt.json').write_text(json.dumps({'status':'PASS','peer':result,'iso_sha256':sha(iso),'serial_sha256':sha(serial)},indent=2)+'\n')
  print('PASS ordinary QTcpSocket and Qt HTTP/1.1 narrow isolated local peer')
 finally:
  peer.stop();q.quit()
  try:p.wait(timeout=5)
  except subprocess.TimeoutExpired:p.terminate();p.wait()
