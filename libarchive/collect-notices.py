#!/usr/bin/env python3
"""Retain the upstream leading copyright/license comments for binary distribution.

Only copies original comments, without compiling, transforming or redistributing
the implementation in this notice artifact.
"""
import re
import sys
from pathlib import Path
src,out=map(Path,sys.argv[1:])
leading=re.compile(rb"\s*(/\*.*?\*/|//[^\r\n]*)",re.DOTALL)
chunks=[b"libarchive upstream source and header notices (verbatim leading comments).\n"
        b"See COPYING for the distribution license and mixed-license summary.\n"]
count=0
for path in sorted(src.iterdir(),key=lambda p:p.name):
    if path.suffix not in (".c",".h") or not path.is_file():
        continue
    data=path.read_bytes();position=0
    while True:
        m=leading.match(data,position)
        if not m:break
        position=m.end()
    notices=data[:position]
    if not any(term in notices.lower() for term in (b"copyright",b"license",b"licence",b"public domain",b"redistribution")):
        continue
    chunks+= [b"\n=== libarchive/"+path.name.encode("ascii")+b" ===\n",notices.rstrip()+b"\n"]
    count+=1
result=b"".join(chunks)
# Require both Regents clauses, the BLAKE2 CC0 choice and ordinary BSD notice.
assert b"Regents of the University of California" in result
assert b"Neither the name of the University" in result
assert b"CC0 1.0 Universal" in result
assert count>100
out.write_bytes(result)
print(f"libarchive: retained {count} original source/header leading notices")
