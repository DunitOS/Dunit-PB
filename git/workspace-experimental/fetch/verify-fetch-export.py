#!/usr/bin/env python3
"""Validate actual native fetched ref, loose/packed objects and exact upstream index."""
import pathlib,subprocess,sys,tempfile,hashlib,json,os,re,shutil
log,peer_repo=map(pathlib.Path,sys.argv[1:]);records=[]
for line in log.read_text(errors='replace').splitlines():
 if '[GIT-FETCH-EXPORT] ' not in line:continue
 if line.startswith('[STDOUT] '):line=line[len('[STDOUT] '):]
 assert line.startswith('[GIT-FETCH-EXPORT] ')
 records.append(line[len('[GIT-FETCH-EXPORT] '):].split())
dirs=set();files={};sizes={}
for rec in records:
 kind,path,*rest=rec;pp=pathlib.PurePosixPath(path)
 assert pp.parts[0]=='fetch' and not pp.is_absolute() and all(x not in ('','.','..') for x in pp.parts)
 if kind=='D':assert not rest and path not in dirs and path not in files;dirs.add(path)
 elif kind=='F':assert len(rest)==1 and path not in dirs and path not in files;sizes[path]=int(rest[0]);assert 0<=sizes[path]<=8192;files[path]=bytearray()
 elif kind=='B':assert len(rest)==2 and path in files and int(rest[0])==len(files[path]);files[path].extend(bytes.fromhex(rest[1]));assert len(files[path])<=sizes[path]
 else:raise ValueError(rec)
assert all(len(data)==sizes[path] for path,data in files.items())
pack_files=[p for p in files if re.fullmatch(r'fetch/\.git/objects/pack/pack-[0-9a-f]{40}\.pack',p)];assert len(pack_files)==1
pack_path=pack_files[0];idx_path=pack_path[:-5]+'.idx';pack=bytes(files[pack_path]);idx=bytes(files[idx_path]);oid=pack[-20:].hex()
assert pack_path.endswith('pack-'+oid+'.pack') and hashlib.sha1(pack[:-20]).digest()==pack[-20:]
assert hashlib.sha1(idx[:-20]).digest()==idx[-20:] and idx[-40:-20]==pack[-20:]
objects={p.split('/')[-2]+p.split('/')[-1] for p in files if re.fullmatch(r'fetch/\.git/objects/[0-9a-f]{2}/[0-9a-f]{38}',p)};assert len(objects)==3
commit=files['fetch/.git/refs/heads/main'].decode().strip();assert re.fullmatch('[0-9a-f]{40}',commit)
assert files['fetch/.git/HEAD']==b'ref: refs/heads/main\n'
result={'pack_bytes':len(pack),'index_bytes':len(idx),'pack_sha1':oid,'pack_sha256':hashlib.sha256(pack).hexdigest(),'index_sha256':hashlib.sha256(idx).hexdigest(),'objects':sorted(objects),'commit':commit,'checks':[]}
with tempfile.TemporaryDirectory(prefix='dunit-git-fetch-oracle-') as tmp:
 root=pathlib.Path(tmp)
 for d in sorted(dirs,key=lambda x:(x.count('/'),x)):(root/d).mkdir(mode=0o700)
 for p,d in files.items():dest=root/p;dest.write_bytes(d);dest.chmod(0o600)
 env={**os.environ,'GIT_CONFIG_NOSYSTEM':'1','GIT_CONFIG_GLOBAL':'/dev/null','HOME':tmp,'LC_ALL':'C'}
 result['independent_oracle']=subprocess.check_output(['git','--version'],text=True,env=env).strip()
 def run(args,cwd='fetch'):return subprocess.run(['git','-C',str(root/cwd),*args],capture_output=True,env=env,check=True)
 def peer(args):return subprocess.run(['git','--git-dir='+str(peer_repo.resolve()),*args],capture_output=True,env=env,check=True).stdout
 assert peer(['rev-parse','refs/heads/main']).decode().strip()==commit
 vp=run(['verify-pack','-v',str(root/idx_path)]);lines=vp.stdout.decode().splitlines();entries=[x.split() for x in lines if re.match('^[0-9a-f]{40} ',x)]
 assert {x[0] for x in entries}==objects and all(len(x)==5 for x in entries) and lines[-1].endswith('.pack: ok')
 result['verify_pack']=[' '.join(x) for x in entries]+['actual fetched pack: ok']
 run(['index-pack','--object-format=sha1','--threads=1','--no-rev-index','-o',str(root/'oracle.idx'),str(root/pack_path)])
 assert (root/'oracle.idx').read_bytes()==idx;result['checks'].append({'independent_index_pack':'native idx byte-exact'})
 shutil.copytree(root/'fetch',root/'packed');objdir=root/'packed/.git/objects'
 for d in list(objdir.iterdir()):
  if re.fullmatch('[0-9a-f]{2}',d.name):shutil.rmtree(d)
 for oid in sorted(objects):
  kind=peer(['cat-file','-t',oid]).decode().strip();source=peer(['cat-file',kind,oid]);loose=run(['cat-file',kind,oid]).stdout;packed=run(['cat-file',kind,oid],cwd='packed').stdout
  assert packed==loose==source;result['checks'].append({'actual_fetched_object':oid,'type':kind,'bytes':len(packed),'sha256':hashlib.sha256(packed).hexdigest()})
 assert run(['log','-1','--format=%H%n%s'],cwd='packed').stdout==peer(['log','-1','--format=%H%n%s'])
 fsck=run(['fsck','--full','--strict'],cwd='packed');assert not fsck.stderr;result['checks'].append({'packed_only_fsck':fsck.returncode})
 assert run(['rev-parse','HEAD'],cwd='packed').stdout.decode().strip()==commit
 result['checks'].append({'packed_only_head':commit})
print(json.dumps(result,indent=2))
