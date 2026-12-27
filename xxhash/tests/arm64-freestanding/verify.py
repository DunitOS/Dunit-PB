#!/usr/bin/env python3
"""Verify ordinary native xxHash stream output without weakening the private test gate."""
import pathlib
import re
import sys
if len(sys.argv) != 4:
    raise SystemExit("usage: verify.py expected.txt gic2-serial.log gic3-serial.log")
expected = pathlib.Path(sys.argv[1]).read_bytes()
assert len(expected) == 416 and len(expected.splitlines()) == 16
for v, path in zip((2, 3), sys.argv[2:]):
    text = pathlib.Path(path).read_text(errors="strict")
    assert f"ARM IRQ armed: GICv{v} timer_intid=" in text
    assert "[ARM-APP-PMM] root frames reclaimed; committed heap growth=0 bytes" in text
    assert "[ARM-APP-FD] common descriptor table: 3 authentic slot bindings retired" in text
    assert "[ARM-APP-CAPTURE] stderr bytes=0 hex=" in text
    assert "image=/app/xxhash_arm_witness" in text
    assert "mapped_heap=1 bytes=4096 reads=1 writes=1 unsupported=0 Exit(0); actual root and streams reclaimed; returns=4 resumes=3" in text
    assert not any(x in text for x in ("[PANIC]", "[ARM-APP-FAIL]", "[ARM-APP-ABORT]"))
    matches = re.findall(r"\[ARM-APP-CAPTURE\] stdout bytes=(\d+) hex=([0-9a-f]+)",text)
    assert len(matches) == 1
    n, encoded = matches[0]
    assert int(n) == len(expected) and bytes.fromhex(encoded) == expected
    print(f"GICv{v}: 32 hashes, exact 416-byte stdout, exit 0 and resource reclaim")
