#!/usr/bin/env python3
import pathlib,re,hashlib,subprocess,tempfile,json,sys
log,pack_path,index_path=map(pathlib.Path,sys.argv[1:]);raw=bytearray()
for line in log.read_text().splitlines():
 m=re.fullmatch(r'\[STDOUT\] \[GIT-PACK-INDEX\] (\d+) ([0-9a-f]+)',line)
 if m:
  assert int(m[1])==len(raw);raw.extend(bytes.fromhex(m[2]))
expected=index_path.read_bytes();assert raw==expected and len(raw)==1184
pack=pack_path.read_bytes()
with tempfile.TemporaryDirectory() as t:
 p=pathlib.Path(t);(p/'native.pack').write_bytes(pack);(p/'native.idx').write_bytes(raw)
 v=subprocess.run(['git','verify-pack','-v',str(p/'native.idx')],capture_output=True,text=True,check=True)
 lines=v.stdout.splitlines();assert any('chain length = 1: 1 object' in l for l in lines);assert lines[-1].endswith('native.pack: ok')
 evidence={'independent_git':subprocess.check_output(['git','--version'],text=True).strip(),'pack_sha256':hashlib.sha256(pack).hexdigest(),'native_index_sha256':hashlib.sha256(raw).hexdigest(),'reference_index_sha256':hashlib.sha256(expected).hexdigest(),'byte_exact':len(raw),'pack_sha1':pack[-20:].hex(),'verify_pack':[*lines[:-1],'native.pack: ok']}
 print(json.dumps(evidence,indent=2))
