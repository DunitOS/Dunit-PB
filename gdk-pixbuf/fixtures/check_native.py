#!/usr/bin/env python3
"""Check normal local native qualification receipts, never guest harness status alone."""
import json, sys
from pathlib import Path
MARKERS=[
 'PIXBUF formats=png,jpeg only',
 'PIXBUF png file=23x17 rgba=391 exact copy=391 scale=1564 flip=391',
 'PIXBUF png save+GIO memory decode=391 exact incremental=391 exact',
 'PIXBUF png large stream=26136 bytes 97x67 rgba=6499 exact multi-chunk',
 'PIXBUF jpeg file=37x29 rgb=1073 peak-error=1 mean-error=0.012116',
 'PIXBUF jpeg save+GIO decode=1073 peak-error=1 mean-error=0.020503',
 'PIXBUF missing file: real G_FILE_ERROR_NOENT',
 'GDK_PIXBUF_NATIVE_OK',
 '[PROCESS-RUN] exited pid=2 code=0',
 '[EXEC] /app/pixbuf_witness returned code=0',
 '[PROCESS-RUN] VFS handles clean',
]
for path in sys.argv[1:]:
 # qemu_test emits a launch diagnostic before the JSON body.
 raw=Path(path).read_text(); receipt=json.loads(raw[raw.index('{'):]);
 assert receipt['ok'] and receipt['booted'] and len(receipt['commands'])==1
 child=receipt['commands'][0]; assert not child['timed_out']
 serial=child['serial_output']; assert all(x in serial for x in MARKERS), serial
 assert not any(x in serial for x in ['FAIL line','USER-FAULT','killed by','panic'])
 invalid=[line for line in serial.splitlines() if '[SYSCALL] invalid syscall number:' in line]
 assert invalid==['[SYSCALL] invalid syscall number: 1145307140']*2, invalid
 print(path+': actual guest exit 0, PNG/JPEG pixels and file results, clean VFS')
