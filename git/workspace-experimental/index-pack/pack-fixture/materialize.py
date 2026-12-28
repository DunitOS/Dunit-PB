#!/usr/bin/env python3
import hashlib, pathlib, re, subprocess, sys
p=pathlib.Path(__file__).with_name('fixture.h')
output=pathlib.Path(sys.argv[1]).resolve(); output.mkdir(parents=True,exist_ok=False)
raw=bytes(int(x,16) for x in re.findall(r'0x([0-9a-f]{2})',p.read_text().split('};',1)[0]))
assert len(raw)==11257 and hashlib.sha256(raw).hexdigest()=='6e79b9759d5f6432aa07f8d9840c2dd2693f14682feeb385ce784f6bd0bfc3cd'
pack=output/'fixture.pack'; idx=output/'reference.idx'; pack.write_bytes(raw)
subprocess.run(['git','index-pack','--object-format=sha1','--no-rev-index','-o',str(idx),str(pack)],check=True)
assert hashlib.sha256(idx.read_bytes()).hexdigest()=='2b01ba9172ef4e9005a1fb13985df0d647d12a3facc78607da56ec3b6286b0c0'
