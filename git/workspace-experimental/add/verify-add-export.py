#!/usr/bin/env python3
"""Independent upstream Git oracle for exact native worktree/index/object export."""
import pathlib, subprocess, sys, tempfile, hashlib, json, os, re, struct
records=[]
for line in pathlib.Path(sys.argv[1]).read_text().splitlines():
    if '[GIT-ADD-EXPORT] ' not in line: continue
    if line.startswith('[STDOUT] '):line=line[len('[STDOUT] '):]
    if not line.startswith('[GIT-ADD-EXPORT] '):raise ValueError(line)
    records.append(line[len('[GIT-ADD-EXPORT] '):].split())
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
base_files={'work/alpha.txt','work/beta.bin','work/empty','work/same.txt','work/.git/HEAD','work/.git/config','work/.git/index'}
assert set(files)>=base_files
object_files=set(files)-base_files
assert len(object_files)==3 and all(re.fullmatch(r'work/\.git/objects/[0-9a-f]{2}/[0-9a-f]{38}',p) for p in object_files)
assert dirs=={'work','work/.git','work/.git/objects','work/.git/objects/info','work/.git/objects/pack','work/.git/refs','work/.git/refs/heads','work/.git/refs/tags'}|{p.rsplit('/',1)[0] for p in object_files}
index=bytes(files['work/.git/index']);sig,version,count=struct.unpack('>4sII',index[:12]);assert (sig,version,count)==(b'DIRC',2,4)
assert hashlib.sha1(index[:-20]).digest()==index[-20:]
# In upstream cacheinfo mode these fields are deliberately unpopulated (no stat cache).
pos=12
for _ in range(count):
    fields=struct.unpack('>10I',index[pos:pos+40]);assert fields[6]==0o100644 and all(x==0 for i,x in enumerate(fields) if i!=6)
    flags=struct.unpack('>H',index[pos+60:pos+62])[0];assert flags&0xf000==0
    end=index.index(b'\0',pos+62);length=end-(pos+62);assert length==(flags&0xfff)
    pos+=(62+length+8)&~7
assert pos==len(index)-20
result={'native_export':{'directories':sorted(dirs),'files':{p:{'size':len(d),'sha256':hashlib.sha256(d).hexdigest()} for p,d in files.items()}},'checks':[],'index':{'format':version,'entries':count,'checksum':index[-20:].hex(),'stat_cache':'unpopulated, no valid/extended flags'}}
with tempfile.TemporaryDirectory(prefix='dunit-git-add-oracle-') as tmp:
    root=pathlib.Path(tmp)
    for d in sorted(dirs,key=lambda x:(x.count('/'),x)): (root/d).mkdir(mode=0o700)
    for p,d in files.items():dest=root/p;dest.write_bytes(d);dest.chmod(0o600)
    env={**os.environ,'GIT_CONFIG_NOSYSTEM':'1','GIT_CONFIG_GLOBAL':'/dev/null','HOME':tmp,'LC_ALL':'C'}
    result['independent_oracle']=subprocess.check_output(['git','--version'],text=True,env=env).strip()
    def run(args):return subprocess.run(['git','-C',str(root/'work'),*args],capture_output=True,env=env,check=True)
    def record(args,want):
        r=run(args);assert r.stdout==want,(args,r.stdout,want);result['checks'].append({'args':args,'stdout_sha256':hashlib.sha256(r.stdout).hexdigest(),'exit':r.returncode})
    stage=[];oids={}
    for name in sorted(p.split('/',1)[1] for p in base_files if not p.startswith('work/.git/')):
        oid=run(['hash-object','--no-filters',name]).stdout.decode().strip();ois=files['work/'+name];assert re.fullmatch('[0-9a-f]{40}',oid)
        oids[name]=oid;record(['cat-file','blob',oid],bytes(ois));stage.append(f'100644 {oid} 0\t{name}\n')
    assert oids['alpha.txt']==oids['same.txt'] and len(set(oids.values()))==3
    assert object_files=={'work/.git/objects/'+o[:2]+'/'+o[2:] for o in oids.values()}
    record(['ls-files','--stage'],''.join(stage).encode())
    record(['diff','--cached','--name-status'],''.join('A\t'+name+'\n' for name in sorted(oids)).encode())
    # Host Git may refresh its own cloned index here; never write back into native receipt.
    record(['status','--porcelain'],''.join('A  '+name+'\n' for name in sorted(oids)).encode())
    r=run(['fsck','--full']);result['checks'].append({'args':['fsck','--full'],'exit':r.returncode,'stderr':r.stderr.decode().strip()})
    result['object_ids']=oids
print(json.dumps(result,indent=2))
