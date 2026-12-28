#!/usr/bin/env python3
"""Rehydrate exactly emitted native workspace dirs/file bytes; independent host Git oracle."""
import pathlib, re, subprocess, sys, tempfile, hashlib, json, os
log=pathlib.Path(sys.argv[1]).read_text()
records=[]
# QEMU may prefix each bounded stdout chunk with [STDOUT] and split a
# logical output line; only recover the observed exact split directory case.
log=log.replace('[STDOUT] [GIT-EXPORT] D \n[STDOUT] bare/refs\n','[STDOUT] [GIT-EXPORT] D bare/refs\n')
for line in log.splitlines():
    if '[GIT-EXPORT] ' not in line: continue
    if line.startswith('[STDOUT] '):line=line[len('[STDOUT] '):]
    if not line.startswith('[GIT-EXPORT] '):raise ValueError(line)
    records.append(line[len('[GIT-EXPORT] '):].split())
if not records: raise RuntimeError('No native export')
dirs=set();files={};sizes={}
for rec in records:
    kind,path,*rest=rec
    pp=pathlib.PurePosixPath(path)
    assert pp.parts[0] in ('work','bare') and not pp.is_absolute() and all(x not in ('','.','..') for x in pp.parts)
    if kind=='D':
        assert not rest and path not in dirs and path not in files
        dirs.add(path)
    elif kind=='F':
        assert len(rest)==1 and path not in dirs and path not in files
        sizes[path]=int(rest[0]); assert 0<=sizes[path]<=512
        files[path]=bytearray()
    elif kind=='B':
        assert len(rest)==2 and path in files and int(rest[0])==len(files[path]); files[path].extend(bytes.fromhex(rest[1]));assert len(files[path])<=sizes[path]
    else: raise ValueError(rec)
assert set(files)=={'work/.git/HEAD','work/.git/config','bare/HEAD','bare/config'}
assert len(dirs)==15
assert all(len(data)==sizes[path] for path,data in files.items())
expected={'work','work/.git','bare'}|{root+'/'+n for root in ('work/.git','bare') for n in ('objects','objects/info','objects/pack','refs','refs/heads','refs/tags')}
assert dirs==expected
result={'native_export':{'directories':sorted(dirs),'files':{p:{'size':len(d),'sha256':hashlib.sha256(d).hexdigest()} for p,d in files.items()}},'checks':[]}
with tempfile.TemporaryDirectory(prefix='dunit-git-oracle-') as tmp:
    root=pathlib.Path(tmp)
    for d in sorted(dirs,key=lambda x:(x.count('/'),x)): (root/d).mkdir(mode=0o700)
    for p,d in files.items():
        dest=root/p; dest.write_bytes(d); dest.chmod(0o600)
    env={**os.environ,'GIT_CONFIG_NOSYSTEM':'1','GIT_CONFIG_GLOBAL':'/dev/null','HOME':tmp,'LC_ALL':'C'}
    result['independent_oracle']=subprocess.check_output(['git','--version'],text=True,env=env).strip()
    def run(cwd,args,want=None):
        r=subprocess.run(['git','-C',str(root/cwd),*args],capture_output=True,env=env,text=True,check=True)
        if want is not None:assert r.stdout.strip()==want,(args,r.stdout,want)
        result['checks'].append({'repo':cwd,'arg':args,'stdout':r.stdout.strip().replace(tmp,'<actual-export>'),'stderr':r.stderr.strip(),'exit':r.returncode})
    run('work',['rev-parse','--is-inside-work-tree'],'true')
    run('work',['rev-parse','--is-bare-repository'],'false')
    run('work',['symbolic-ref','HEAD'],'refs/heads/dev/example')
    run('work',['config','--local','--get','core.filemode'],'false')
    run('work',['config','--local','--get','core.symlinks'],'false')
    run('work',['status','--porcelain'],'')
    run('work',['fsck','--full'])
    run('bare',['rev-parse','--is-bare-repository'],'true')
    run('bare',['symbolic-ref','HEAD'],'refs/heads/main')
    run('bare',['config','--local','--get','core.filemode'],'false')
    run('bare',['config','--local','--get','core.symlinks'],'false')
    run('bare',['fsck','--full'])
print(json.dumps(result,indent=2))
