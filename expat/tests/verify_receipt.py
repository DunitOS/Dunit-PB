#!/usr/bin/env python3
"""Validate actual native local fixtures and exact target library build receipt."""
import hashlib,json,subprocess
from pathlib import Path
root=Path('.')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def artifact(p,path=None):return {'path':path or str(p),'sha256':sha(p),'bytes':p.stat().st_size}
commit='bbdb35e85b68284cb20ad8876c56e9b80175babb'
sig=json.loads((root/'proof/signature-status.json').read_text()); assert sig['commit']==commit and sig['tag_verified'] and sig['commit_verified'] and sig['tag_reason']==sig['commit_reason']=='valid'
assert (root/'proof/source-revision.txt').read_text().splitlines()[0]==commit
prefix=root/'stage/system'; repeat=root/'stage-repeat/system'; paths=sorted(p.relative_to(prefix) for p in prefix.rglob('*') if p.is_file()); assert paths==sorted(p.relative_to(repeat) for p in repeat.rglob('*') if p.is_file()); assert all((prefix/p).read_bytes()==(repeat/p).read_bytes() for p in paths)
archive=prefix/'lib/libexpat.a'; headers=subprocess.check_output(['readelf','-h',str(archive)],text=True); assert headers.count('REL (Relocatable file)')==headers.count('ELF64')==headers.count('Advanced Micro Devices X86-64')==6
assert not list(prefix.rglob('*.so*')); config=(prefix/'include/expat_config.h').read_text()
assert all('#define '+i in config for i in ('HAVE_GETENTROPY','HAVE_GETRANDOM','HAVE_SYSCALL_GETRANDOM'))
assert '#define XML_POOR_ENTROPY' not in config
records=[]
for lane,bootmarker in [('cpu','rdseed=1 rdrand=1 trusted=ready source=cpu'),('virtio-modern','rdseed=0 rdrand=0 trusted=ready source=virtio')]:
 p=root/f'proof/native-{lane}.json'; d=json.loads(p.read_text()); serial=root/f'build/qemu-{lane}/qemu-serial.full.log'; s=serial.read_text(); assert d['ok'] and d['booted'] and d['markers_checked'] and d['exit_code']==0 and not d['missing_markers'] and not d['forbidden_hits']
 assert bootmarker in d['boot_serial'] and bootmarker in s
 assert len(d['commands'])==1 and d['commands'][0]['command']=='exec /app/expat_native_local' and not d['commands'][0]['timed_out']
 out=d['commands'][0]['serial_output']; assert all(x in out for x in ('[EXPAT-NATIVE] chunk=170 calls=1','[EXPAT-NATIVE] chunk=7 calls=25','[EXPAT-NATIVE] chunk=1 calls=170','3 ordinary parsing cases PASS','[EXEC] /app/expat_native_local returned code=0','[PROCESS-RUN] VFS handles clean')); assert out.count('tags=3 entries=2 attrs=5 UTF-8 PASS')==3
 assert '[PANIC]' not in s and '[USER-FAULT]' not in s and 'VFS handles leaked' not in s and 'AT_RANDOM compatibility-only' not in s
 records.append({'lane':lane,'actual_entropy_source':bootmarker,'report':artifact(p),'serial':artifact(serial),'cases':[{'chunk':170,'calls':1},{'chunk':7,'calls':25},{'chunk':1,'calls':170}], 'exit':0,'vfs_handles_clean':True,'passed':True})
receipt={'format':1,'package':'expat','version':'2.11.0','license':'MIT','source_commit':commit,'source_signature':sig,'target':'x86_64','mode':'musl-static','musl_revision':'7492af8fcdc070c546769403091930f7b55add76','musl_libc_a_sha256':'5d7b25547537849f735c0bea1eca5dd7876480eb5d9e253a0ac08ad9f4e417e9','compiler':'native musl wrapper, GCC 14.2.0 baseline x86_64','cmake':'3.31.6','archive_format':'ELF64 REL x86_64; 6 native members','reproducibility':'two independent builds entire staged install byte-identical','target_artifacts':[artifact(prefix/p,'system/'+str(p)) for p in paths],'witness_elf':artifact(root/'build/overlay/app/expat_native_local','/app/expat_native_local'),'local_xml':artifact(root/'recipe/expat/tests/local.xml','/data/expat-local.xml'),'kernel_sha256':sha(root/'build/native-iso/boot/kernel.elf'),'root_archive_sha256':sha(root/'build/native-iso/boot/root-archive.bin'),'iso_sha256':sha(root/'build/expat-native.iso'),'native_qemu':{'machine':'q35','firmware':'BIOS','accel':'tcg','vcpus':4,'mem_mib':512,'lanes':records},'limits':['Experimental trusted local generated XML only; upstream explicitly warns unresolved security issues.','No untrusted XML production, hostile input, fuzzing, security audit, or full upstream suite claim.','Actual witness uses successful native getentropy before each parser and official XML_SetHashSalt16Bytes; never fabricated entropy.','Unmodified upstream library retains its own fallback behavior, so no unavailable-source safety claim or parser invocation without a trusted seed.','QEMU trusted platform source functionality only, not hardware entropy certification or ARM runtime.','Expected musl brk ENOSYS diagnostics precede successful mmap-backed allocation.']}
(root/'recipe/expat/proofs/x86_64.json').write_text(json.dumps(receipt,indent=2)+'\n')
print('Expat 2.11.0 official signed pin: full staged repeat byte-identical; 6 x86 REL members; actual positive native 2/2 lanes, 3/3 benign XML cases each.')
