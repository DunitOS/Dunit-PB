#!/usr/bin/env python3
import pathlib,subprocess,sys,tempfile,hashlib,json,os,re,struct,shutil
records=[]
for line in pathlib.Path(sys.argv[1]).read_text().splitlines():
 if '[GIT-PACKOUT-EXPORT] ' not in line:continue
 if line.startswith('[STDOUT] '):line=line[len('[STDOUT] '):]
 assert line.startswith('[GIT-PACKOUT-EXPORT] ')
 records.append(line[len('[GIT-PACKOUT-EXPORT] '):].split())
dirs=set();files={};sizes={}
for rec in records:
 kind,path,*rest=rec;pp=pathlib.PurePosixPath(path)
 assert pp.parts[0] in ('work','roundtrip.pack','roundtrip.idx') and not pp.is_absolute() and all(x not in ('','.','..') for x in pp.parts)
 if kind=='D':assert not rest and path not in dirs and path not in files;dirs.add(path)
 elif kind=='F':assert len(rest)==1 and path not in dirs and path not in files;sizes[path]=int(rest[0]);assert 0<=sizes[path]<=8192;files[path]=bytearray()
 elif kind=='B':assert len(rest)==2 and path in files and int(rest[0])==len(files[path]);files[path].extend(bytes.fromhex(rest[1]));assert len(files[path])<=sizes[path]
 else:raise ValueError(rec)
assert all(len(data)==sizes[path] for path,data in files.items())
pack=bytes(files['roundtrip.pack']);idx=bytes(files['roundtrip.idx']);assert len(pack)==373 and len(idx)==1212
assert struct.unpack('>4sII',pack[:12])==(b'PACK',2,5) and hashlib.sha1(pack[:-20]).digest()==pack[-20:]
assert hashlib.sha1(idx[:-20]).digest()==idx[-20:] and idx[-40:-20]==pack[-20:]
objects={p.split('/')[-2]+p.split('/')[-1] for p in files if re.fullmatch(r'work/\.git/objects/[0-9a-f]{2}/[0-9a-f]{38}',p)};assert len(objects)==5
commit=files['work/.git/refs/heads/main'].decode().strip()
result={'pack_bytes':len(pack),'index_bytes':len(idx),'pack_sha1':pack[-20:].hex(),'pack_sha256':hashlib.sha256(pack).hexdigest(),'index_sha256':hashlib.sha256(idx).hexdigest(),'objects':sorted(objects),'commit':commit,'checks':[]}
with tempfile.TemporaryDirectory(prefix='dunit-git-packout-oracle-') as tmp:
 root=pathlib.Path(tmp)
 for d in sorted(dirs,key=lambda x:(x.count('/'),x)):(root/d).mkdir(mode=0o700)
 for p,d in files.items():dest=root/p;dest.write_bytes(d);dest.chmod(0o600)
 env={**os.environ,'GIT_CONFIG_NOSYSTEM':'1','GIT_CONFIG_GLOBAL':'/dev/null','HOME':tmp,'LC_ALL':'C'}
 result['independent_oracle']=subprocess.check_output(['git','--version'],text=True,env=env).strip()
 def run(args,cwd='work',data=None):return subprocess.run(['git','-C',str(root/cwd),*args],capture_output=True,env=env,check=True,input=data)
 vp=run(['verify-pack','-v',str(root/'roundtrip.idx')]);lines=vp.stdout.decode().splitlines();entries=[x.split() for x in lines if re.match('^[0-9a-f]{40} ',x)]
 assert {x[0] for x in entries}==objects and all(len(x)==5 for x in entries) and lines[-1].endswith('roundtrip.pack: ok')
 result['verify_pack']=[' '.join(x) for x in entries]+['roundtrip.pack: ok']
 run(['index-pack','--object-format=sha1','--threads=1','--no-rev-index','-o',str(root/'oracle.idx'),str(root/'roundtrip.pack')])
 assert (root/'oracle.idx').read_bytes()==idx;result['checks'].append({'independent_index_pack':'native idx byte-exact'})
 # Compare a host pack produced from the exact observed object order. Output
 # need not be byte-identical across zlib versions; record exact result.
 order=[x[0] for x in sorted(entries,key=lambda x:int(x[4]))]
 hp=run(['pack-objects','--stdout','--window=0','--no-reuse-delta','--no-reuse-object'],data=('\n'.join(order)+'\n').encode()).stdout
 result['checks'].append({'independent_pack_objects_byte_exact':hp==pack,'host_pack_sha256':hashlib.sha256(hp).hexdigest()})
 # Preserve original exported loose repository as oracle; make another copy
 # with ONLY the actual native packed objects and native refs/config/index.
 shutil.copytree(root/'work',root/'packed')
 objdir=root/'packed/.git/objects'
 for d in list(objdir.iterdir()):
  if re.fullmatch('[0-9a-f]{2}',d.name):shutil.rmtree(d)
 packed_base=objdir/'pack'/('pack-'+pack[-20:].hex());pathlib.Path(str(packed_base)+'.pack').write_bytes(pack);pathlib.Path(str(packed_base)+'.idx').write_bytes(idx)
 for oid in sorted(objects):
  kind=run(['cat-file','-t',oid]).stdout.decode().strip()
  loose=run(['cat-file',kind,oid]).stdout; packed=run(['cat-file',kind,oid],cwd='packed').stdout
  assert packed==loose;result['checks'].append({'packed_object':oid,'type':kind,'bytes':len(packed),'sha256':hashlib.sha256(packed).hexdigest()})
 fsck=run(['fsck','--full','--strict'],cwd='packed');assert not fsck.stderr;result['checks'].append({'packed_only_fsck':fsck.returncode})
 assert run(['rev-parse','HEAD'],cwd='packed').stdout.decode().strip()==commit
 result['checks'].append({'packed_only_head':commit})
print(json.dumps(result,indent=2))
