#!/usr/bin/env python3
"""Read-only public HTTPS qualification, exact stock Minimal client, review only.

Requires a standard GitHub-hosted runner with ordinary public network. No proxy,
local peer, host forwarding, attached data disks, installation or deployment.
The private test ISO is never uploaded. Passing verifies one pinned source only.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys

OS_REV = "8027a9e8d536a49f61abde99f984c3ae4ca0bb67"
PB_BASE = "206fa41dfd10056aadcef52eff0a58e37fbe44fb"
LIMINE_REV = "aad3edd370955449717a334f0289dee10e2c5f01"
TOOLCHAIN = "nightly-2026-12-26"
SOURCE = "https://github.com/DunitOS/Dunit-PB/releases/download/source-bzip2-1.0.8-ab5a0317/bzip2-1.0.8.tar.gz"
SOURCE_SIZE = 810029
SOURCE_SHA = "ab5a03176ee106d3f0fa90e381da478ddae405918153cca248e682cd0c4a2269"
X1_URL = "https://letsencrypt.org/certs/isrgrootx1.der"
X1_SHA = "96bcec06264976f37460779acf28c5a7cfe8a3c0aae11a8ffcee05c0bddf08c6"
ROOTS_SHA = "1cda571aefdadca3ee42cda9e536071f849aae71a9e2650145d33448bb44d603"
NEG_PEM_SHA = "6aaaf71cdf0238b7e8f26f5646b577aad7489d7e2947d6371b6df76d9228a810"
NEG_DER_SHA = "f195866036d382d1e07e52679180b814d79f1a74892114b0a2d4cfc46c622268"
NEG_ROOTS_SHA = "2a3490b7820e49550d9986e31cdc6dc1183353cf13578374d169c87a2ca519a7"
LIMINE_FILES = {
    "BOOTX64.EFI": (249856, "51ca2b20ed14bbc678a396cdfb0c1d941acbc155cabebc9bfafabe4cdae1be73"),
    "limine-uefi-cd.bin": (2949120, "0ea0aa408c464014a306840acc843dc564e54f602b2077852ceb34178488bd03"),
}
APPS = {
    "dsh": "", "dufetch": "", "calc": "", "fsck_dunit": "",
    "pbc": "release-discovery,github-release-fetch", "init": "github-release-fetch",
    "netd": "", "pbc_fetcher": "p384-certs,github-release-fetch",
}
ROUTE = f"DUNIT-PBC-SOURCE-FETCH-V1\nurl={SOURCE}\nsize={SOURCE_SIZE}\nsha256={SOURCE_SHA}\n".encode()
SERVICE = b'name = "pbc-fetcher"\nexec = "/system/libexec/pbc_fetcher"\nnet_connect = 2\nrestart = "never"\ncritical = false\nmax_restarts = 0\n'
READY = "[INIT] live-terminal: shell ready"
VOLATILE = "[DUNIT-ROOT] live-terminal persist=volatile; no disk mount"
DHCP = "[NETD] DHCP bound 10.0.2.15"
NETD_GRANT = "[INIT] netd: network grant delivered"
NETD_SPAWN = "[INIT] netd: spawn pid="
REQUEST = "[PBC-SOURCE] requesting sealed HTTPS fetcher"
ADMIT = "[INIT] pbc-fetcher: Live source requested"
GRANT = "[INIT] pbc-fetcher: network grant delivered"
SPAWN = "[INIT] pbc-fetcher: spawn pid="
REDIRECT = "[PBC-FETCH] reviewed GitHub Release redirect admitted (one hop)"
FETCH = "[PBC-FETCH] HTTPS verified 810029 bytes, fresh /tmp/pbc-net-inbox/bzip2-source.tar.gz; no activation"
RESULT = "[INIT] pbc-fetcher: Live result recorded"
DONE = "pbc: verified source bzip2, 810029 bytes at /tmp/pbc-net-inbox/bzip2-source.tar.gz; not installed"
VERIFY = "pbc: verified bzip2 source archive, 810029 bytes; not installed"
REPEAT = "pbc: Live source inbox not fresh"
DENY = "[PBC-FETCH] refused: TLS error (UntrustedRoot)"
DENY_CLI = "pbc: requested HTTPS source fetch failed"
NO_SOURCE = "pbc: ENOENT"
STOP = "[INIT] live-terminal: stopped"
INIT_EXIT = "[EXEC] /app/init returned code=0"
CLEAN = "[PROCESS-RUN] VFS handles clean"
DMA_RETIRED = "[NET:e1000] reset, BME off, ring pointers clear; DMA retired"
COMMON = [READY, VOLATILE, NETD_GRANT, NETD_SPAWN, DHCP, REQUEST, ADMIT, GRANT, SPAWN, RESULT, STOP, INIT_EXIT, CLEAN, DMA_RETIRED, " trusted=ready source="]
FATAL = ["[PANIC]", "[USER-FAULT]", "[BOOT-GPT] candidate", "Persistent filesystem mounted at /persist",
         "[PROCESS-RUN] VFS handles leaked", "gui_server: desktop ready", "[PBC-LIVE]",
         "retirement uncertain", "network grant failed", "live-terminal: shell restart"]
# Never persist an ephemeral signed redirect URL. Fail closed if off-contract
# output contains a query at the asset origin or any known signing parameters.
SENSITIVE = re.compile(rb"release-assets\.githubusercontent\.com[^\r\n \"\\]*(?:\?|%3f)|[?&](?:sig|signature|jwt|x-amz-signature|x-ms-signature)=", re.IGNORECASE)

def require(condition, reason):
    if not condition:
        raise ValueError(reason)

def sha(data):
    return hashlib.sha256(data).hexdigest()

def pinned(data, size, digest):
    require(len(data) == size and sha(data) == digest, "pinned object extent/digest mismatch")
    return data

def capture(args, cwd):
    return subprocess.check_output(args, cwd=cwd, text=True).strip()

def logged(args, cwd, out):
    with out.open("w") as log:
        log.write("command: " + repr([str(arg) for arg in args]) + "\n")
        log.flush()
        subprocess.run(args, cwd=cwd, stdout=log, stderr=subprocess.STDOUT, check=True)

def write_json(path, value):
    path.write_text(json.dumps(value, indent=2, sort_keys=True) + "\n")

def dcrt(der):
    data = b"DCRT" + struct.pack("<IIQI", 1, 1, 1, 1) + struct.pack("<I", len(der)) + der
    return data + hashlib.sha256(data).digest()

def validate_checkouts(root, pb):
    require(capture(["git", "rev-parse", "HEAD"], root) == OS_REV, "wrong OS revision")
    require(capture(["git", "rev-parse", "HEAD"], root/"limine") == LIMINE_REV, "wrong Limine revision")
    for path in (root, root/"limine", pb):
        # Nested independent checkouts and fresh output are untracked only.
        require(not capture(["git", "status", "--porcelain", "--untracked-files=no"], path),
                "tracked checkout is dirty")
    for leaf, (size, digest) in LIMINE_FILES.items():
        pinned((root/"limine"/leaf).read_bytes(), size, digest)
    recipe = pb/"bzip2/package.toml"
    require(capture(["git", "hash-object", str(recipe)], pb) == "f83db45cdfc89f973b5c9b2e3c584e84cd0397cd",
            "bzip2 PB recipe not pinned")
    require(SOURCE_SHA.encode() in recipe.read_bytes(), "recipe digest mismatch")
    # The exact OS author policy is compared byte-for-byte, not synthesized.
    require((root/"userspace/system_apps/pbc_bzip2_fetch.github.policy").read_bytes() == ROUTE,
            "immutable source route changed")
    require((root/"images/minimal/installed-network-v1/pbc-fetcher.toml").read_bytes() == SERVICE,
            "immutable service policy changed")
    return {"os_revision": OS_REV, "pb_recipe_base": PB_BASE, "pb_review_revision": capture(["git","rev-parse","HEAD"],pb),
            "limine_revision": LIMINE_REV, "route": SOURCE, "source_size": SOURCE_SIZE, "source_sha256": SOURCE_SHA,
            "features": APPS, "network": "ordinary QEMU user network E1000, no forwarding or peer"}

def build_native(root, work, evidence):
    # Mirror stock kernel/link and native app target flags from the exact OS
    # Makefile. Explicit feature additions affect the private fixture only.
    compiler = ["cargo", "+" + TOOLCHAIN, "build", "--release", "--locked"]
    base_flags = ["-Z", "build-std-features=compiler-builtins-mem", "-Z", "json-target-spec"]
    logged(["rustc", "+"+TOOLCHAIN, "-Vv"], root, evidence/"rustc.log")
    logged([sys.executable, "tools/gen_cpu_local.py", "--check"], root, evidence/"abi.log")
    kernel_target = work/"kernel-target"
    logged(compiler + ["--target-dir",str(kernel_target),"-Z", "build-std=core,alloc,compiler_builtins"] + base_flags,
           root/"kernel", evidence/"kernel-build.log")
    kernel = work/"kernel.elf"
    lib = kernel_target/"x86_64-unknown-none/release/libkernel.a"
    logged(["ld.lld", "--gc-sections", "-T", str(root/"kernel/linker.ld"), "-o", str(kernel), str(lib)],
           root, evidence/"kernel-link.log")
    logged([sys.executable, "tools/check_kernel_elf.py", str(kernel)], root, evidence/"kernel-elf-check.log")
    apps = work/"apps"
    apps.mkdir()
    userspace_target = work/"userspace-target"
    for name, features in APPS.items():
        manifest_dir = root/"userspace/system_apps"/name
        flags = compiler + ["--target-dir",str(userspace_target),"--target", "../../../userspace/x86_64-unknown-none.json", "-Z", "build-std=core,alloc"] + base_flags
        if features:
            flags += ["--features", features]
        logged(flags, manifest_dir, evidence/f"{name}-build.log")
        out = userspace_target/"x86_64-unknown-none/release"/name
        shutil.copyfile(out, apps/name)
    logged([sys.executable, "tools/check_userspace_elf.py", *map(str, sorted(apps.iterdir()))],
           root, evidence/"userspace-elf-check.log")
    write_json(evidence/"native-elf-digests.json",
               {p.name: {"bytes":p.stat().st_size,"sha256":sha(p.read_bytes())} for p in [kernel,*sorted(apps.iterdir())]})
    return kernel, apps

def roots(root, work):
    # Official public root checked against the exact upstream + native offline
    # witness. Never accept a VDS or CI proxy CA or a caller-provided root.
    x1 = work/"X1.der"
    subprocess.run(["curl","--fail","--silent","--show-error","--proto","=https",
                    "--max-time","60","--output",str(x1),X1_URL], check=True)
    good = pinned(dcrt(pinned(x1.read_bytes(),1391,X1_SHA)),1451,ROOTS_SHA)
    pem = root/"userspace/cert-store/tests_ca1.pem"
    require(sha(pem.read_bytes()) == NEG_PEM_SHA, "test CA changed")
    der = subprocess.check_output(["openssl","x509","-in",str(pem),"-outform","DER"])
    bad = pinned(dcrt(pinned(der,414,NEG_DER_SHA)),474,NEG_ROOTS_SHA)
    require(good != bad, "unrelated test authority not distinct")
    return {"positive":good,"untrusted":bad}

def create_media(root, work, evidence, kernel, apps, bundles):
    # Same stock Minimal profile and audited diskless fixture packer; no test
    # peer or local data, no PBC worker/all-rights image, no installer assets.
    sys.path.insert(0,str(root/"tools"))
    from check_image_profile import read_archive, verify_entries
    from pack_pbc_network_fixture import make_fixture_iso
    stock_dir=work/"stock-apps"
    stock_dir.mkdir()
    for name in APPS:
        if name != "pbc_fetcher":
            shutil.copyfile(apps/name,stock_dir/name)
    archive=work/"stock-minimal.bin"
    logged([sys.executable,"tools/pack_initrd.py","--profile","minimal","--userspace-dir",str(stock_dir),
            "--assets-dir",str(root/"assets"),"--services-dir",str(root/"services"),
            "--config","limine_minimal_live.conf","--out",str(archive)],root,evidence/"pack-stock.log")
    entries=read_archive(archive.read_bytes())
    verify_entries(entries,"minimal")
    require(not any("bzip2" in path or "installer" in path for path in entries), "unexpected stock payload")
    media={}
    for label,bundle in bundles.items():
        extras={"/system/libexec/pbc_fetcher":(apps/"pbc_fetcher").read_bytes(),
                "/system/boot-services/pbc-fetch-on-request.policy":SERVICE,
                "/system/boot-services/pbc-fetch.v1":ROUTE,
                "/system/boot-services/pbc-roots.dcrt":bundle}
        iso=work/(label+".iso")
        make_fixture_iso(entries,extras,iso,kernel=kernel,console="live-terminal")
        # Inspect actual on-media root archive and config, rather than relying
        # only on producer intent. This ISO stays in runner temp.
        extracted=work/(label+".archive")
        config=work/(label+".conf")
        for path,out in [("/boot/root-archive.bin",extracted),("/boot/limine/limine.conf",config)]:
            logged(["xorriso","-osirrox","on","-indev",str(iso),"-extract",path,str(out)],
                   root,evidence/(label+"-"+out.suffix[1:]+".log"))
        require(read_archive(extracted.read_bytes())==entries|extras,"packed root archive differs")
        cfg=config.read_text()
        require("dunit.root=live-terminal" in cfg and "installer-esp.img" not in cfg
                and "installer-bios.bin" not in cfg,"not a diskless Live config")
        inventory=subprocess.check_output(["xorriso","-indev",str(iso),"-find","/","-type","f","-exec","echo"],
                                          text=True,stderr=subprocess.DEVNULL)
        require("installer" not in inventory.lower(),"unexpected installer ISO content")
        write_json(evidence/(label+"-media.json"),{"archive_entries":sorted(entries|extras),
                   "iso_bytes":iso.stat().st_size,"iso_sha256":sha(iso.read_bytes()),
                   "roots_sha256":sha(bundle),"iso_files":inventory.splitlines(),"diskless":True})
        media[label]=iso
    return media

def action(cmd, marker, seconds=120):
    return [{"type_text":cmd,"key_interval_ms":70},{"wait_marker":marker,"timeout":seconds},{"delay_ms":500}]

def marker_plan(positive):
    wanted=[DONE,VERIFY,REPEAT,FETCH,REDIRECT] if positive else [DENY,DENY_CLI,NO_SOURCE]
    forbidden=[DENY,DENY_CLI,"[PBC-FETCH] refused"] if positive else [DONE,VERIFY,FETCH,REDIRECT]
    actions=[{"wait_marker":DHCP,"timeout":120},{"delay_ms":2500}]
    actions+=action("pbc --fetch-source bzip2",DONE if positive else DENY_CLI)
    actions+=action("pbc --verify-source bzip2 /tmp/pbc-net-inbox/bzip2-source.tar.gz",VERIFY if positive else NO_SOURCE)
    if positive:
        actions+=action("pbc --fetch-source bzip2",REPEAT)
    actions+=action("exit",STOP)
    return {"run":{"ready_marker":READY,"actions":actions,"trusted_entropy":True},
            "required":COMMON+wanted,"forbidden":FATAL+forbidden}

def qemu_argv(root, iso, lane, markers):
    return [sys.executable,str(root/"tools/qemu_test.py"),"--iso",str(iso),"--uefi",
            "--accel","tcg","--cpus","2","--mem","1024M","--qmp-transport","stdio",
            "--workdir",str(lane),"--markers-file",str(markers),"--post-boot-delay","3",
            "--boot-timeout","180","--timeout","420","--cmd-timeout","120","--json",
            "--qemu-arg=-nic","--qemu-arg=none","--qemu-arg=-netdev","--qemu-arg=user,id=pbc-public",
            "--qemu-arg=-device","--qemu-arg=e1000,netdev=pbc-public","--qemu-arg=-rtc","--qemu-arg=base=utc"]

def verify_serial(serial, positive):
    plan=marker_plan(positive)
    require(all(marker in serial for marker in plan["required"]),"missing native marker")
    require(not any(marker in serial for marker in plan["forbidden"]),"forbidden native marker")
    for marker in (ADMIT,GRANT,SPAWN,RESULT,NETD_GRANT,NETD_SPAWN):
        require(serial.count(marker)==1,"one-shot/single-netd contract")
    def ordered(markers):
        positions=[serial.index(m) for m in markers]
        require(positions==sorted(set(positions)),"native marker sequence mismatch")
    ordered([VOLATILE,READY,NETD_GRANT,NETD_SPAWN,DHCP,REQUEST,ADMIT,GRANT,SPAWN,RESULT])
    if positive:
        require(serial.count(REDIRECT)==1,"not exactly one redirect")
        ordered([SPAWN,REDIRECT,FETCH,RESULT,DONE,VERIFY,REPEAT,STOP,INIT_EXIT,CLEAN])
    else:
        ordered([SPAWN,DENY,RESULT,DENY_CLI,NO_SOURCE,STOP,INIT_EXIT,CLEAN])
    worker=int(re.search(re.escape(SPAWN)+r"(\d+)",serial).group(1))
    netd=int(re.search(re.escape(NETD_SPAWN)+r"(\d+)",serial).group(1))
    require(worker>0 and netd>0 and worker!=netd,"invalid process identity evidence")
    def wait(pid):
        matches=list(re.finditer(r"\[WAIT\] pid="+str(pid)+r" kind=(\d+) code=(-?\d+)\b",serial))
        require(len(matches)==1,"missing/duplicate matching process retirement")
        return matches[0]
    worker_wait,netd_wait=wait(worker),wait(netd)
    kind,code=map(int,worker_wait.groups())
    require(kind==0 and ((code==0)==positive),"unexpected fetcher exit")
    require(serial.index(FETCH if positive else DENY)<worker_wait.start()<serial.index(RESULT),"fetcher not reaped before result")
    require(tuple(map(int,netd_wait.groups()))==(0,-9),"netd not intentionally retired by init")
    require(serial.index(REPEAT if positive else NO_SOURCE)<serial.index(DMA_RETIRED)<netd_wait.start()<serial.index(STOP),
            "netd/DMA not retired after source result")
    return {"worker_pid":worker,"worker_kind":kind,"worker_exit":code,"netd_pid":netd,
            "netd_kind":int(netd_wait.group(1)),"netd_exit":int(netd_wait.group(2)),
            "redirects":1 if positive else 0,"verified_source_bytes":SOURCE_SIZE if positive else 0,
            "unrelated_ca_refused":not positive}

def retain_safe(lane, evidence):
    # Inspect before copying any file. Unexpected secret-like query strings
    # are not printed even on failure. Only approved diagnostic filenames.
    safe=True
    for name in ("markers.json","result.json","stderr.log","qemu-serial.log","qemu-serial.full.log"):
        src=lane/name
        if src.is_file():
            raw=src.read_bytes()
            if SENSITIVE.search(raw):
                safe=False
                (evidence/(name+".withheld")).write_text("Unexpected signed redirect parameters; diagnostic withheld.\n")
            else:
                (evidence/name).write_bytes(raw)
    return safe

def boot_case(root, work, evidence, iso, positive):
    lane=work/("positive-boot" if positive else "untrusted-boot")
    lane.mkdir()
    evidence.mkdir()
    markers=lane/"markers.json"
    write_json(markers,marker_plan(positive))
    with (lane/"result.json").open("w") as out,(lane/"stderr.log").open("w") as err:
        proc=subprocess.run(qemu_argv(root,iso,lane,markers),cwd=root,stdout=out,stderr=err,timeout=560)
    require(retain_safe(lane,evidence),"diagnostic withheld")
    require(proc.returncode==0,"native QEMU gate failed")
    result=json.loads((lane/"result.json").read_text())
    require(result["ok"] and result["booted"] and result["markers_checked"],"native QEMU gate did not pass")
    proof=verify_serial((lane/"qemu-serial.full.log").read_text(errors="strict"),positive)
    write_json(evidence/"native-proof.json",proof)
    return proof

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ("os","work","evidence"):
        parser.add_argument("--"+name,required=True,type=Path)
    args=parser.parse_args()
    pb=Path(__file__).resolve().parents[1]
    root,work,evidence=(args.os.resolve(),args.work.resolve(),args.evidence.resolve())
    require(os.environ.get("GITHUB_ACTIONS")=="true" and os.environ.get("RUNNER_ENVIRONMENT")=="github-hosted",
            "public guest test is restricted to the ordinary hosted CI runner")
    require(not any(os.environ.get(name) for name in ("HTTP_PROXY","HTTPS_PROXY","ALL_PROXY","http_proxy","https_proxy","all_proxy")),
            "public guest test requires ordinary direct runner networking")
    require(work.is_relative_to(Path(os.environ["RUNNER_TEMP"]).resolve()) and evidence.is_relative_to(Path(os.environ["RUNNER_TEMP"]).resolve()),
            "fresh runner temp work paths required")
    evidence.mkdir(parents=True,exist_ok=False)
    work.mkdir(parents=True,exist_ok=False)
    receipt={"status":"not-qualified","scope":"diskless review; never a release"}
    try:
        receipt.update(validate_checkouts(root,pb))
        kernel,apps=build_native(root,work,evidence)
        bundles=roots(root,work)
        media=create_media(root,work,evidence,kernel,apps,bundles)
        results={}
        for label in ("positive","untrusted"):
            try:
                results[label]={"ok":True,"proof":boot_case(root,work,evidence/label,media[label],label=="positive")}
            except (ValueError,OSError,subprocess.SubprocessError,KeyError,AttributeError) as error:
                # Exceptions may contain ephemeral network response strings.
                results[label]={"ok":False,"error_type":type(error).__name__}
                lane=work/(label+"-boot")
                if lane.is_dir():
                    dest=evidence/label
                    dest.mkdir(exist_ok=True)
                    retain_safe(lane,dest)
        receipt["cases"]=results
        if all(result["ok"] for result in results.values()):
            receipt["status"]="qualified-one-pinned-native-source"
    finally:
        write_json(evidence/"summary.json",receipt)
    print("Native public HTTPS review:",receipt["status"])
    return 0 if receipt["status"]=="qualified-one-pinned-native-source" else 1

if __name__=="__main__":
    raise SystemExit(main())
