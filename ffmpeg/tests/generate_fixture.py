#!/usr/bin/env python3
"""Generate ordinary deterministic two-channel 8 kHz 16-bit PCM, 1 second."""
import argparse
import struct
import wave
from pathlib import Path
parser=argparse.ArgumentParser();parser.add_argument('path',type=Path);args=parser.parse_args()
raw=b''.join(struct.pack('<hh',(i%101-50)*200,(i%67-33)*300) for i in range(8000))
with wave.open(str(args.path),'wb') as out:
    out.setnchannels(2);out.setsampwidth(2);out.setframerate(8000);out.writeframes(raw)
