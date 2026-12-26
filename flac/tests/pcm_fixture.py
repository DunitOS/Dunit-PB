#!/usr/bin/env python3
"""Independent expected PCM byte hashes for two non-musical codec test signals.

No audio file is written. Fixed-frequency integer sine lookup, silence,
ramp/extrema and deterministic PRNG are ordinary codec verification values.
"""
import hashlib
import json
import math
from pathlib import Path
import sys

SINE=tuple(round(12000*math.sin(2*math.pi*i/48)) for i in range(48))
MASK=0xffffffff

def mix(value):
    value &= MASK
    value ^= (value<<13)&MASK
    value ^= value>>17
    value ^= (value<<5)&MASK
    return value&MASK

def sample(bits,i,c):
    if bits==16:
        if i<16384:return SINE[(i+12*c)%48]
        if i<24576:return 0
        if i<32768:
            if i%257==0:return 32767 if c else -32768
            if i%257==1:return -32768 if c else 32767
            return ((i*17+c*7919)&0xffff)-32768
        return (mix(i ^ (c*0x85ebca6b) ^ 0x9e3779b9)&0xffff)-32768
    if bits==24:
        if i<8192:return SINE[i%48]*512
        if i<16384:return 0
        if i<24576:
            if i%257==0:return -8388608
            if i%257==1:return 8388607
            return ((i*521)&0xffffff)-8388608
        return (mix(i^0x7f4a7c15)&0xffffff)-8388608
    raise ValueError(bits)

def cases():
    out=[]
    for bits,channels,rate,frames in ((16,2,48000,65537),(24,1,44100,32771)):
        data=b"".join(sample(bits,i,c).to_bytes(bits//8,"little",signed=True)
                      for i in range(frames) for c in range(channels))
        fnv=2166136261
        for b in data:fnv=((fnv^b)*16777619)&MASK
        out.append({"bits":bits,"channels":channels,"rate":rate,"frames":frames,
                    "pcm_bytes":len(data),"fnv":f"{fnv:08x}","md5":hashlib.md5(data).hexdigest(),
                    "sha256":hashlib.sha256(data).hexdigest()})
    return out

if __name__=="__main__":
    vals=cases()
    if len(sys.argv)==2:
        out=Path(sys.argv[1])
        arrays=[]
        arrays.append("/* Generated independent expected technical PCM checksums. */")
        arrays.append("static const int sine48[48]={"+",".join(map(str,SINE))+"};")
        for c in vals:
            bits=c["bits"];md5=bytes.fromhex(c["md5"])
            arrays.append("static const unsigned char expected_md5_"+str(bits)+"[16]={"+",".join(f"0x{x:02x}" for x in md5)+"};")
            arrays.append("#define EXPECTED_FNV_"+str(bits)+" 0x"+c["fnv"]+"u")
        out.write_text("\n".join(arrays)+"\n")
    print(json.dumps(vals,indent=2))
