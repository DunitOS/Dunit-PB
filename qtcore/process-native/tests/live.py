#!/usr/bin/env python3
"""Actual fixed native helper in ordinary guest, no synthetic Qt event path."""
from pathlib import Path
import argparse,sys,time,subprocess,json,hashlib
ap=argparse.ArgumentParser()
ap.add_argument("iso",type=Path);ap.add_argument("out",type=Path)
ap.add_argument("--os",type=Path,required=True);ap.add_argument("--firmware",type=Path,required=True)
a=ap.parse_args();sys.path.insert(0,str(a.os.resolve()/"tools"))
from qemu_test import Qmp,build_qemu_command
out=a.out.resolve();out.mkdir();serial=out/"serial.log"
command=build_qemu_command(a.iso.resolve(),False,"tcg","1024",out/"qmp",serial,["-L",str(a.firmware.resolve()),"-nic","none","-smp","2"],qmp_transport="stdio")
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def wait(marker,t=90):
    until=time.monotonic()+t
    while time.monotonic()<until:
        s=serial.read_text(errors="replace") if serial.exists() else ""
        if any(m in s for m in ("[QPROCESS-NATIVE] FAIL","[USER-FAULT]","[PANIC]")):
            raise RuntimeError("actual guest failure; see serial")
        if marker in s:return
        time.sleep(.1)
    raise RuntimeError("missing actual marker "+marker)
with (out/"qemu-stderr.log").open("wb") as err:
    p=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err)
    q=Qmp(out/"qmp",reader=p.stdout,writer=p.stdin)
    observed=False
    try:
        q.connect()
        for marker in ("[QPROCESS-NATIVE] stream PASS stdout=70001 stderr=66003",
                       "[QPROCESS-NATIVE] immediate PASS output exact exit=7",
                       "[QPROCESS-NATIVE] restart positive PASS wide exit=256 POSIX exit=0",
                       "[QPROCESS-NATIVE] restart negative PASS wide exit=-1 POSIX exit=255",
                       "[QPROCESS-NATIVE] missing PASS actual FailedToStart",
                       "[QPROCESS-NATIVE] blocking PASS actual timeout and complete outputs",
                       "[QPROCESS-NATIVE] detached unsupported PASS",
                       "[QPROCESS-NATIVE] PASS managed local QProcess",
                       "[GUI-EXIT] app=qprocess_parent kind=0 code=0","clients=0 (spawn slot freed)"):
            wait(marker)
        observed=True
        print("PASS actual feature-on native QProcess")
    finally:
        q.quit()
        try:p.wait(timeout=5)
        except subprocess.TimeoutExpired:p.terminate();p.wait()

if observed:
    (out/"receipt.json").write_text(json.dumps({"status":"PASS","serial_sha256":digest(serial),"serial_bytes":serial.stat().st_size,"iso_sha256":digest(a.iso.resolve())},indent=2)+"\n")
