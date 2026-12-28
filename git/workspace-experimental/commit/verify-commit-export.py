#!/usr/bin/env python3
"""Validate actual native root commit/index/refs/reflogs against independent upstream Git."""
import pathlib, subprocess, sys, tempfile, hashlib, json, os, re, struct
records=[]
for line in pathlib.Path(sys.argv[1]).read_text().splitlines():
    if '[GIT-COMMIT-EXPORT] ' not in line: continue
    if line.startswith('[STDOUT] '):line=line[len('[STDOUT] '):]
    if not line.startswith('[GIT-COMMIT-EXPORT] '):raise ValueError(line)
    records.append(line[len('[GIT-COMMIT-EXPORT] '):].split())
if not records: raise RuntimeError('No native export')
dirs=set();files={};sizes={}
for rec in records:
    kind,path,*rest=rec; pp=pathlib.PurePosixPath(path)
    assert pp.parts[0]=='work' and not pp.is_absolute() and all(x not in ('','.','..') for x in pp.parts)
    if kind=='D':
        assert not rest and path not in dirs and path not in files;dirs.add(path)
    elif kind=='F':
        assert len(rest)==1 and path not in dirs and path not in files;sizes[path]=int(rest[0]);assert 0<=sizes[path]<=8192;files[path]=bytearray()
    elif kind=='B':
        assert len(rest)==2 and path in files and int(rest[0])==len(files[path]);files[path].extend(bytes.fromhex(rest[1]));assert len(files[path])<=sizes[path]
    else: raise ValueError(rec)
assert all(len(data)==sizes[path] for path,data in files.items())
base_files={'work/alpha.txt','work/beta.bin','work/empty','work/same.txt','work/.git/HEAD','work/.git/config','work/.git/index','work/.git/refs/heads/main','work/.git/logs/HEAD','work/.git/logs/refs/heads/main'}
assert set(files)>=base_files
object_files=set(files)-base_files
assert len(object_files)==5 and all(re.fullmatch(r'work/\.git/objects/[0-9a-f]{2}/[0-9a-f]{38}',p) for p in object_files)
assert dirs=={'work','work/.git','work/.git/objects','work/.git/objects/info','work/.git/objects/pack','work/.git/refs','work/.git/refs/heads','work/.git/refs/tags','work/.git/logs','work/.git/logs/refs','work/.git/logs/refs/heads'}|{p.rsplit('/',1)[0] for p in object_files}
index=bytes(files['work/.git/index']);sig,version,count=struct.unpack('>4sII',index[:12]);assert (sig,version,count)==(b'DIRC',2,4) and hashlib.sha1(index[:-20]).digest()==index[-20:]
commit=files['work/.git/refs/heads/main'].decode().strip();assert re.fullmatch('[0-9a-f]{40}',commit)
assert files['work/.git/logs/HEAD']==files['work/.git/logs/refs/heads/main']
result={'native_export':{'directories':sorted(dirs),'files':{p:{'size':len(d),'sha256':hashlib.sha256(d).hexdigest()} for p,d in files.items()}},'checks':[],'index':{'format':version,'entries':count,'checksum':index[-20:].hex()},'commit':commit}
with tempfile.TemporaryDirectory(prefix='dunit-git-commit-oracle-') as tmp:
    root=pathlib.Path(tmp)
    for d in sorted(dirs,key=lambda x:(x.count('/'),x)): (root/d).mkdir(mode=0o700)
    for p,d in files.items():dest=root/p;dest.write_bytes(d);dest.chmod(0o600)
    env={**os.environ,'GIT_CONFIG_NOSYSTEM':'1','GIT_CONFIG_GLOBAL':'/dev/null','HOME':tmp,'LC_ALL':'C',
         'GIT_AUTHOR_NAME':'Dunit Fixture','GIT_AUTHOR_EMAIL':'fixture@example.invalid','GIT_AUTHOR_DATE':'@1760000000 +0500',
         'GIT_COMMITTER_NAME':'Dunit Fixture Committer','GIT_COMMITTER_EMAIL':'committer@example.invalid','GIT_COMMITTER_DATE':'@1760000060 +0000'}
    result['independent_oracle']=subprocess.check_output(['git','--version'],text=True,env=env).strip()
    def run(args,cwd='work',data=None):return subprocess.run(['git','-C',str(root/cwd),*args],capture_output=True,env=env,check=True,input=data)
    def record(args,want):
        r=run(args);assert r.stdout==want,(args,r.stdout,want);result['checks'].append({'args':args,'stdout_sha256':hashlib.sha256(r.stdout).hexdigest(),'exit':r.returncode})
    stage=[];tree_entries=[];oids={}
    for name in sorted(p.split('/',1)[1] for p in base_files if not p.startswith('work/.git/')):
        oid=run(['hash-object','--no-filters',name]).stdout.decode().strip();ois=files['work/'+name];assert re.fullmatch('[0-9a-f]{40}',oid)
        oids[name]=oid;record(['cat-file','blob',oid],bytes(ois));stage.append(f'100644 {oid} 0\t{name}\n');tree_entries.append(f'100644 blob {oid}\t{name}\n')
    tree=run(['rev-parse','HEAD^{tree}']).stdout.decode().strip();assert re.fullmatch('[0-9a-f]{40}',tree)
    assert object_files=={'work/.git/objects/'+o[:2]+'/'+o[2:] for o in {*oids.values(),tree,commit}}
    record(['ls-files','--stage'],''.join(stage).encode())
    record(['ls-tree','HEAD'],''.join(tree_entries).encode())
    record(['rev-parse','HEAD'],(commit+'\n').encode())
    record(['log','-1','--format=%H%n%s'],(commit+'\nFirst native commit\n').encode())
    record(['log','-1','--format=%an%n%ae%n%at%n%ai%n%cn%n%ce%n%ct%n%ci'],b'Dunit Fixture\nfixture@example.invalid\n1760000000\n2025-10-09 13:53:20 +0500\nDunit Fixture Committer\ncommitter@example.invalid\n1760000060\n2025-10-09 08:54:20 +0000\n')
    record(['reflog','show','--format=%H%x09%gs'],(commit+'\tcommit (initial): First native commit\n').encode())
    record(['status','--porcelain'],b'')
    r=run(['fsck','--full','--strict']);result['checks'].append({'args':['fsck','--full','--strict'],'exit':r.returncode,'stderr':r.stderr.decode().strip()})
    # Independently generate the same tree and commit from the observed native
    # worktree bytes in a separate fresh repository; never substitute these
    # objects for the native exported ones above.
    (root/'reference').mkdir();run(['init','--template=','-b','main'],cwd='reference')
    for name in oids:(root/'reference'/name).write_bytes(files['work/'+name])
    run(['add','--',*sorted(oids)],cwd='reference')
    ref_tree=run(['write-tree'],cwd='reference').stdout.decode().strip();assert ref_tree==tree
    ref_commit=run(['commit-tree',ref_tree,'-m','First native commit'],cwd='reference').stdout.decode().strip();assert ref_commit==commit
    result['independently_generated']={'tree':ref_tree,'commit':ref_commit}
    result['object_ids']=oids;result['tree']=tree
print(json.dumps(result,indent=2))
