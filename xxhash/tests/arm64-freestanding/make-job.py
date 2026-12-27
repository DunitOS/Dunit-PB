#!/usr/bin/env python3
"""Create only a private Dunit read-only fixture job, not a release image."""
from pathlib import Path
import struct
import sys
if len(sys.argv) != 2:
    raise SystemExit("usage: make-job.py WITNESS_BUILD_DIR")
root = Path(sys.argv[1])
elf = (root / "xxhash_arm.elf").read_bytes()
data = (root / "data.bin").read_bytes()
assert elf[:4] == b"\x7fELF" and len(data) == 3072
entries = {b"/app/xxhash_arm_witness": elf, b"/assets/xxhash-input.bin": data}
with (root / "root-archive.bin").open("xb") as out:
    out.write(struct.pack("<8sI", b"DUNITRD1", len(entries)))
    for name, value in sorted(entries.items()):
        out.write(struct.pack("<II", len(name), len(value)))
        out.write(name)
        out.write(value)
(root / "selector.txt").write_text("DUNIT-PRIVATE-STATIC-APP-1\n/app/xxhash_arm_witness\n/assets/xxhash-input.bin\n")
