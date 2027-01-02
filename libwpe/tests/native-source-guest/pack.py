#!/usr/bin/env python3
"""Pack an exact non-installing source witness (no compiled libwpe or probes)."""
import argparse
import hashlib
import io
import json
from pathlib import Path, PurePosixPath
import sys
import tarfile
p=argparse.ArgumentParser(description=__doc__)
for name in ('os-root','stock-archive','native-apps','kernel','restore','sdk-inventory','source-archive','egl-header','khr-header','runner','audit','out','receipt-dir'):
    p.add_argument('--'+name,type=Path,required=True)
a=p.parse_args()
root=a.os_root.resolve(strict=True)
sys.path.insert(0,str(root/'tools'))
from check_image_profile import read_archive
from pack_pbc_live_test import make_iso
from pack_pbc_source_live import check,SDK_PIN
here=Path(__file__).resolve().parent
if a.receipt_dir.exists() or a.receipt_dir.is_symlink() or a.receipt_dir.resolve().is_relative_to(Path('/dev')):
    raise SystemExit('fresh regular receipt directory required')
a.receipt_dir.mkdir(parents=True)
restore=a.restore.resolve(strict=True)
inventory=sorted(json.loads(a.sdk_inventory.read_bytes()),key=lambda e:e['path'])
canonical=(json.dumps(inventory,sort_keys=True,separators=(',',':'))+'\n').encode()
if len(inventory)!=2252 or hashlib.sha256(canonical).hexdigest()!=SDK_PIN:
    raise RuntimeError('SDK inventory identity differs')
extras={}
strict=restore/'unpacked/sdk-sysroot-static';localized=restore/'localized-runtime/libcxx';packages=restore/'unpacked/packages';resource=restore/'unpacked/llvm/LLVM-23.1.5-Linux-X64/lib/clang/23/include'
for e in inventory:
    path=e['path'];relative=path.removeprefix('/clang-sdk/')
    if path.startswith('/clang-res/include/'):file=resource/path.removeprefix('/clang-res/include/')
    elif path.startswith('/clang-sdk/include/c++/v1/'):file=localized/relative
    elif path.startswith('/clang-sdk/include/'):file=strict/relative
    elif path=='/clang-sdk/lib/libclang_rt.builtins-x86_64.a':file=packages/'builtins/libclang_rt.builtins-x86_64.a'
    elif path=='/clang-sdk/lib/libc++.a':file=localized/'lib/libc++.a'
    elif path=='/clang-sdk/lib/libc++abi.a':file=packages/'libcxxabi/lib/libc++abi.a'
    elif path=='/clang-sdk/lib/libunwind.a':file=packages/'libunwind/lib/libunwind.a'
    elif path.startswith('/clang-sdk/lib/'):file=strict/relative
    else:raise RuntimeError('SDK path outside exact toolchain')
    extras[path]=check(file,e['sha256'],16*1024*1024)
for dest,name,size,sha in [
 ('/app/clang','clang-v7',68510600,'92833b69842380f9c8dd0368ed230e67238c76e51b118949d246bd8bb7bdec20'),
 ('/app/ld.lld','ld.lld-v6',41485960,'089254bc755cdceffda157952251a126abef01ea27b59bac41eaf69171ad8273'),
 ('/app/llvm-ar','llvm-ar-v2',8273928,'a7100803612c2ea99b91477fbaf84059b525cbbab5a724a3d945738bcbabf06e')]:
    extras[dest]=check(restore/'clang-native-fixture'/name,sha,size,True)
# Verify original immutable upstream release, read only selected source files;
# never extract paths to the host or execute the downloaded build script.
source=check(a.source_archive,'c880fa8d607b2aa6eadde7d6d6302b1396ebc38368fe2332fa20e193c7ee1420',16*1024*1024)
with tarfile.open(fileobj=io.BytesIO(source),mode='r:xz') as tar:
    prefix='libwpe-1.16.3/'
    for m in tar.getmembers():
        if not m.name.startswith(prefix):continue
        rel=m.name.removeprefix(prefix)
        if rel!='COPYING' and not ((rel.startswith('src/') or rel.startswith('include/wpe/')) and PurePosixPath(rel).suffix in ('.h','.c','.cpp')):continue
        path=PurePosixPath(rel)
        if path.is_absolute() or '..' in path.parts or not m.isfile() or not 0<m.size<=256*1024:
            raise RuntimeError('unexpected source member')
        dest='/wpe-src/'+rel
        if dest in extras:raise RuntimeError('duplicate source member')
        extras[dest]=tar.extractfile(m).read()
for path,src,sha in [
 ('EGL/eglplatform.h',a.egl_header,'25b5391655effcf363a38fa00c3154f356a3eab3d35dc067847875513cf1e441'),
 ('KHR/khrplatform.h',a.khr_header,'7b1e01aaa7ad8f6fc34b5c7bdf79ebf5189bb09e2c4d2e79fc5d350623d11e83')]:
    extras['/wpe-headers/'+path]=check(src,sha,128*1024)
extras['/wpe-src/wpe_probe.c']=check(here.parent/'wpe_probe.c','718b976cb262250790b31e7c96468b6a8dfa9c3b8edacc77f5d081427f3f7dba',128*1024)
extras['/wpe-src/pasteboard_probe.c']=check(here/'pasteboard_probe.c','20733f1f603a408573956d4d4b1edbd86f9d83e7d764060b092073c3b08eca14',128*1024)
base=['--no-default-config','--target=x86_64-unknown-dunit','--sysroot=/clang-sdk','-resource-dir=/clang-res']
common=['-I/wpe-src/include','-I/wpe-src/src','-I/wpe-headers','-DEGL_NO_PLATFORM_SPECIFIC_TYPES','-DWPE_COMPILATION','-O2','-Wall']
c='alloc input-xkb key-unicode pasteboard process renderer-backend-egl renderer-host version view-backend gamepad loader-static'.split()
cpp='pasteboard-generic pasteboard-noop'.split()
def rsp(name,args):
    dest='/wpe-rsp/'+name+'.rsp';extras[dest]='\n'.join(args).encode()+b'\n'
extras['/wpe-src/link-smoke.cpp']=b'#include <string>\n#include <cstdio>\nint main(){std::string x="Dunit native"; if(x.size()!=12)return 1; puts("WPE_EXPLICIT_LLD_PASS");return 0;}\n'
rsp('link-smoke',['--driver-mode=g++']+base+['-std=c++20','/wpe-src/link-smoke.cpp','-o','/tmp/link-smoke'])
for name in c+cpp:
    cxx=name in cpp
    rsp(name,(['--driver-mode=g++'] if cxx else [])+base+common+['-std=c++20' if cxx else '-std=c17','-c','/wpe-src/src/'+name+('.cpp' if cxx else '.c'),'-o','/tmp/'+name+'.o'])
rsp('archive',['rcsD','/tmp/libwpe-1.0.a']+['/tmp/'+name+'.o' for name in sorted(c+cpp)])
for name in ['wpe_probe','pasteboard_probe']:
    rsp(name,base+['-I/wpe-src/include','-std=c17','-O2','-Wall','-c','/wpe-src/'+name+'.c','-o','/tmp/'+name+'.o'])
    rsp(name+'-link',['--driver-mode=g++']+base+['/tmp/'+name+'.o','/tmp/libwpe-1.0.a','-o','/tmp/'+name])
def witness(path):
    if path.is_symlink() or not path.is_file() or not 0<path.stat().st_size<=4*1024*1024:
        raise RuntimeError('bounded ordinary witness executable required')
    b=path.read_bytes()
    if not b.startswith(b'\x7fELF\x02\x01\x01') or b[16:20]!=b'\x02\x00\x3e\x00':raise RuntimeError('native static witness ELF identity')
    return b
extras['/app/wpe-native-build']=witness(a.runner)
extras['/app/wpe-native-audit']=witness(a.audit)
commands=['exec /app/wpe-native-build smoke','exec /app/wpe-native-build build']
summary='WPE_NATIVE_BUILD_PASS 13 upstream objects, archive, 2 executed probes, audited'
required=['WPE_EXPLICIT_LLD_PASS']+[name+'.o' for name in sorted(c+cpp)]+[
 'WPE_NATIVE_PROBE_PASS 1.16.3 size=1003x651 frames=2 activity=3-to-1 refresh=60000 input=2 no_renderer=ENOTSUP',
 'WPE_CPP_PASTEBOARD_PASS two_types copy_order read clear','WPE_NATIVE_AUDIT_END 18 files',summary]
required.extend('WPE_NATIVE_STEP '+tag+' pid=' for tag in ['link-smoke','smoke-execute',*c,*cpp,'archive','archive-list','wpe_probe','wpe_probe-link','wpe_probe-execute','pasteboard_probe','pasteboard_probe-link','pasteboard_probe-execute','audit'])
actions={}
for cmd,marker,deadline in [(commands[0],required[0],180),(commands[1],summary,750)]:
    actions[cmd]=[{'wait_marker':marker,'timeout':deadline},{'wait_marker':'[EXEC] /app/wpe-native-build returned code=0','timeout':30},{'wait_marker':'[PROCESS-RUN] VFS handles clean','timeout':30}]
entries=read_archive(check(a.stock_archive,'c4f9a54cb8695d48ca7f751ebe70780e1f79c407510e58b6a318a515ea59d300',177828,True))
for name in ['calc','dsh','dufetch','fsck_dunit']:
    entries['/app/'+name]=witness(a.native_apps/name)
if set(entries)&set(extras) or any(p.endswith(('.o','.a')) and not p.startswith('/clang-sdk/') for p in extras):
    raise RuntimeError('unexpected prebuilt package or overlap')
(a.receipt_dir/'markers.json').write_text(json.dumps({'run':{'cmd':commands,'command_actions':actions},'required':required,'forbidden':['[PANIC]','[USER-FAULT]','WPE_NATIVE_PROBE_FAIL','WPE_CPP_PASTEBOARD_FAIL','WPE_NATIVE_AUDIT_FAILED','WPE_NATIVE_BUILD_FAILED','WPE_NATIVE_CHILD_FAIL','WPE_NATIVE_SPAWN_FAIL']},indent=2)+'\n')
(a.receipt_dir/'input-inventory.json').write_text(json.dumps([{'path':p,'size':len(data),'sha256':hashlib.sha256(data).hexdigest()} for p,data in sorted((entries|extras).items())],indent=2)+'\n')
make_iso(entries,extras,a.out,kernel=a.kernel)
