#!/usr/bin/env python3
"""Compare both emitted WebM/Opus streams in a QEMU HDA WAV to the independent mono decoder reference."""
from array import array
import argparse, hashlib, math, sys
from pathlib import Path
import struct
RATE=48000
REF='eaf9e744cbf28ec5161ef38e2c6bfca8100e6e93162a39a7c6b1bec325930f94'
def s16(raw):
    a=array('h',raw)
    if sys.byteorder!='little':a.byteswap()
    return a
def spans(a):
    s=[]; last=-RATE
    for i,x in enumerate(a):
        if abs(x)<256: continue
        if i-last>RATE//40: s.append([i,i])
        s[-1][1]=i; last=i
    return s
def verify(capture, ref_file):
    refb=ref_file.read_bytes()
    if len(refb)!=96000 or hashlib.sha256(refb).hexdigest()!=REF: raise ValueError('wrong independent decoder fixture')
    ref=s16(refb); data=capture.read_bytes()
    if len(data)<44 or data[:4]!=b'RIFF' or data[8:16]!=b'WAVEfmt ' or struct.unpack_from('<IHHIIHH',data,16)!=(16,1,2,RATE,RATE*4,4,16) or data[36:40]!=b'data' or (len(data)-44)%4: raise ValueError('expected 48 kHz stereo S16LE WAV')
    n=struct.unpack_from('<I',data,40)[0]
    if n not in (0,len(data)-44): raise ValueError('data size mismatch')
    pcm=s16(data[44:]); left,right=pcm[::2],pcm[1::2]
    if left!=right: raise ValueError('stereo channels differ')
    rs=spans(ref);ss=spans(left)
    if len(rs)!=1 or len(ss)!=2: raise ValueError(f'expected two independent bursts, got {ss}')
    for c,(start,end) in zip(('vp8','vp9'),ss):
        # Align the first threshold crossing in the independent waveform; tolerate
        # only +/- 2 samples of alignment ambiguity, NOT arbitrary matching offsets.
        offsets=[start-rs[0][0]+j for j in range(-2,3)]
        offsets=[x for x in offsets if x>=0 and x+len(ref)<=len(left)]
        if not offsets: raise ValueError('capture truncated before/after decoded packet stream')
        off=min(offsets,key=lambda x:sum((left[x+i]-ref[i])**2 for i in range(rs[0][0]-16,rs[0][0]+256)))
        peak=max(abs(left[off+i]-v) for i,v in enumerate(ref))
        e=sum((left[off+i]-v)**2 for i,v in enumerate(ref))
        if peak>4 or e>len(ref): raise ValueError(f'{c}: PCM mismatches peak={peak} rms={(e/len(ref))**0.5:.3f}')
        if abs((end-start)-(rs[0][1]-rs[0][0]))>4: raise ValueError('tone ends at a different time')
        # Opus transients near onset/release ring around zero. Measure pitch on the
        # steady middle half. The strict *complete* sample comparator above still
        # checks every transient and both silent tails against independent FFmpeg.
        quarter=(end-start)//4
        cross=[i for i in range(start+quarter,end-quarter) if left[i]<=0<left[i+1]]
        hz=RATE*(len(cross)-1)/(cross[-1]-cross[0])
        if not 521<hz<525: raise ValueError(f'unexpected diagnostic frequency: {hz}')
        print(f'[GST-HDA-WAV] {c}+Opus 48000 stereo frames, {hz:.2f} Hz, peak sample difference {peak}, squared error {e}, left==right PASS')
if __name__=='__main__':
    a=argparse.ArgumentParser(description=__doc__);a.add_argument('capture',type=Path);a.add_argument('reference',type=Path);s=a.parse_args();verify(s.capture,s.reference)
