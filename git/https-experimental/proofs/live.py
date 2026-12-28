import sys, time, subprocess, ssl, threading, json, hashlib
from pathlib import Path
D=Path(__file__).resolve().parent
R=D.parent
sys.path.insert(0,str(R/'git-local-os/tools'))
from net_https_transport import NetHttpsPeer, EthernetPeer
from qemu_test import Qmp,build_qemu_command,network_peer_arguments,trusted_entropy_arguments
class FixtureStopped(Exception): pass

class GitPeer(NetHttpsPeer):
    def __init__(self,out):
        EthernetPeer.__init__(self,out)
        self._done=threading.Event(); self._stages=set(); self.requests=[]
        ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        ctx.minimum_version=ctx.maximum_version=ssl.TLSVersion.TLSv1_3
        ctx.load_cert_chain(str(D/'peer/pki/server.pem'),str(D/'peer/pki/server.key'))
        self._contexts={443:ctx}
    def _receive(self, connection):
        try: return super()._receive(connection)
        except ValueError as exc:
            if self._stop.is_set() and str(exc)=='missing Ethernet length prefix':
                raise FixtureStopped from exc
            raise
    def _exchange(self, connection):
        try: return super()._exchange(connection)
        except FixtureStopped: return
    def _handle_http(self,method,path):
        self.requests.append([method,path])
        if [method,path]!=['GET','/repository.git/info/refs?service=git-upload-pack']:
            raise ValueError(f'Unexpected local fixture request: {method} {path}')
        payload=(D/'peer/advert-http').read_bytes()
        self._stages.add('git_advertisement_sent')
        return b'HTTP/1.1 200 OK\r\nContent-Type: application/x-git-upload-pack-advertisement\r\n'+f'Content-Length: {len(payload)}\r\n'.encode()+b'\r\n'+payload
    def _finish_exchange(self):
        return {**super()._finish_exchange(),'requests':self.requests}

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
lane=sys.argv[1]; out=D/lane/('verified-refusal-run' if lane=='verify-off' else 'final-run'); out.mkdir(); peer=GitPeer(out); peer.start()
serial=out/'serial.log'; iso=D/lane/'final.iso'; ref=(D/'peer/ref.txt').read_text().strip()
extra=['-L',str(R/'QtHostTools/qemu-data'),'-cpu','max','-smp','2']+network_peer_arguments('e1000',(peer.endpoint,))
command=build_qemu_command(iso,False,'tcg','512',out/'qmp',serial,trusted_entropy_arguments(extra,'x86_64'),qmp_transport='stdio')
with (out/'qemu-stderr.log').open('wb') as err:
    p=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err); q=Qmp(out/'qmp',reader=p.stdout,writer=p.stdin)
    try:
        q.connect(); until=time.monotonic()+80
        while time.monotonic()<until:
            text=serial.read_text(errors='replace') if serial.exists() else ''
            if '[INIT] git-https-direct-fixture: stopped (restart policy)' in text:break
            if p.poll() is not None:break
            time.sleep(.2)
        text=serial.read_text(errors='replace') if serial.exists() else ''
        result=peer.stop(); print(result)
        required=['[INIT] git-https-direct-fixture: network grant delivered']
        if lane!='verify-off': required.append('[NETD] IPv4 static bound 192.0.2.12')
        ok=result['ok'] and all(m in text for m in required) and not any(m in text for m in ['[USER-FAULT]','[PANIC]'])
        if lane=='trusted':
            ok=ok and ref in text and 'refs/heads/main' in text and '[INIT] git-https-direct-fixture: exited cleanly (code 0)' in text and 'tls_handshake_ok' in result['stages'] and 'git_advertisement_sent' in result['stages'] and result['requests']==[['GET','/repository.git/info/refs?service=git-upload-pack']]
        elif lane=='verify-off':
            ok=ok and 'Dunit Git HTTPS transport requires HTTPS and verified certificates' in text and '[INIT] git-https-direct-fixture: exited code=128 (failure)' in text and not result['requests'] and result['packets']==0
        else:
            ok=ok and 'mbedTLS: The certificate is not correctly signed by the trusted CA' in text and '[INIT] git-https-direct-fixture: exited code=128 (failure)' in text and 'tls_handshake_ok' not in result['stages'] and not result['requests']
        (out/'receipt.json').write_text(json.dumps({'status':'PASS' if ok else 'FAIL','lane':lane,'expected_ref':ref,'iso':sha(iso),'serial':sha(serial),'wire':result},indent=2)+'\n')
        print('result',lane,ok); print('\n'.join(text.splitlines()[-35:]))
    finally:
        peer.stop();q.quit()
        try:p.wait(timeout=5)
        except subprocess.TimeoutExpired:p.terminate();p.wait()
