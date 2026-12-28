#!/usr/bin/env python3
"""Compare actual framebuffer Code128 + QR module centers to independent host oracle."""
from pathlib import Path
import sys,json,hashlib
from PIL import Image,ImageChops
out=Path(sys.argv[1]); oracle=Path(sys.argv[2])
lines=oracle.read_text().splitlines();assert lines[0]=="20 255 1" and lines[2]=="58 25 25"
row=lines[1]; rows=lines[3:]; assert len(row)==255 and len(rows)==25 and all(len(r)==25 for r in rows)
im=Image.open(out/'code128.png').convert('RGB');px=im.load();y=250
bs=[x for x in range(313,1074) if max(px[x,y])<100];lo,hi=min(bs),max(bs)
actual=''.join('1' if max(px[int(lo+(i+.5)*(hi-lo+1)/len(row)),y])<128 else '0' for i in range(len(row)))
assert actual==row,"Code 128 module mismatch"
qr=Image.open(out/'qrcode2.png').convert('RGB');px=qr.load()
xy=[(x,y) for y in range(147,420) for x in range(314,1070) if max(px[x,y])<100]
x0,x1=min(x for x,y in xy),max(x for x,y in xy);y0,y1=min(y for x,y in xy),max(y for x,y in xy)
actual_qr=[''.join('1' if max(px[int(x0+(i+.5)*(x1-x0+1)/25),int(y0+(j+.5)*(y1-y0+1)/25)])<128 else '0' for i in range(25)) for j in range(25)]
assert actual_qr==rows,"QR module mismatch"
serial=(out/'serial.log').read_text(errors='replace')
for marker in ('[ZINT-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=before','[ZINT-STRICT] main stack size=1048576 guard=4096 auxv pthread attributes verified phase=after','[ZINT-STRICT] original application returned successfully on initial pthread','[GUI-EXIT] app=zint-qt kind=0 code=0','gui_server: reaped client'):
 assert marker in serial.replace('\n[STDOUT] ','')
assert all(x not in serial for x in ('[USER-FAULT]','[PANIC]','application failed:'))
sha=lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
for p in out.glob('*.png'):
 if p.with_suffix('.ppm').exists():assert ImageChops.difference(Image.open(p).convert('RGB'),Image.open(p.with_suffix('.ppm')).convert('RGB')).getbbox() is None
receipt={'status':'PASS','entropy':'trusted=ready source=virtio' if 'trusted=ready source=virtio' in serial else 'trusted=not-ready source=none','ordinary_initial_thread':True,'initial_stack':1048576,'guard':4096,'code128_modules':255,'qr_modules':625,'payload':'dunit local test 123','code128_bounds':[lo,hi,y],'qr_bounds':[x0,y0,x1,y1],'code128_mismatches':0,'qr_mismatches':0,'screenshots':{p.name:sha(p) for p in sorted(out.glob('*.png'))},'serial_sha256':sha(out/'serial.log'),'serial_bytes':(out/'serial.log').stat().st_size}
(out/'receipt.json').write_text(json.dumps(receipt,indent=2)+'\n')
print(f"PASS native Code128 255/255 and QR 625/625 exact host upstream module oracle; {receipt['entropy']}")
