#!/usr/bin/env python3
"""Original synthetic geometry: independent PNG via zlib, JPEG via host Pillow."""
from pathlib import Path
import struct, zlib, sys, hashlib
from PIL import Image
out=Path(sys.argv[1]); out.mkdir(parents=True,exist_ok=True)
def chunk(kind,data):
 return struct.pack('>I',len(data))+kind+data+struct.pack('>I',zlib.crc32(kind+data)&0xffffffff)
w,h=23,17
rgba=bytes(v for y in range(h) for x in range(w) for v in ((x*13+y*7)%256,(x*3+y*17)%256,(x*19+y*11)%256,(x*5+y*9)%256))
raw=b''.join(b'\x00'+rgba[y*w*4:(y+1)*w*4] for y in range(h))
png=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,6,0,0,0))+chunk(b'IDAT',zlib.compress(raw,9))+chunk(b'IEND',b'')
(out/'generated.png').write_bytes(png)
# Smooth grayscale gradient encoded by independent host fixture generator.
w,h=37,29
pixels=bytes(16+x*4+y*3 for y in range(h) for x in range(w))
image=Image.frombytes('L',(w,h),pixels)
image.save(out/'generated.jpg',format='JPEG',quality=95,optimize=False,progressive=False)
# 97x67 RGBA, deterministic geometric noise-like byte texture to require
# multiple bounded native stream reads. No external image content.
w,h=97,67
state=0x5EED1234
pixels=bytearray()
for _ in range(w*h*4):
 state ^= (state << 13)&0xffffffff; state ^= state >> 17; state ^= (state << 5)&0xffffffff
 state &= 0xffffffff
 pixels.append(state&255)
raw=b''.join(b'\x00'+pixels[y*w*4:(y+1)*w*4] for y in range(h))
large=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,6,0,0,0))+chunk(b'IDAT',zlib.compress(raw,9))+chunk(b'IEND',b'')
assert len(large)>2*8192
(out/'generated-large.png').write_bytes(large)
for name in ['generated.png','generated.jpg','generated-large.png']:
 data=(out/name).read_bytes(); print(name,len(data),hashlib.sha256(data).hexdigest())
