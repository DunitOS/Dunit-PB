import pathlib,subprocess,hashlib,json,sys
b=pathlib.Path(sys.argv[1]).resolve();out=pathlib.Path(sys.argv[2]).resolve();out.mkdir(exist_ok=True)
paths=['gdk/dunit/libgdk-dunit.a','gdk/libgdk.a','gsk/libgsk.a','gtk/css/libgtk_css.a','gtk/svg/libgtk_svg.a']
receipt={}
for rel in paths:
 archive=b/rel
 if not archive.exists():continue
 names=subprocess.check_output(['ar','t',str(archive)],text=True).splitlines();members=[]
 for name in names:
  obj=pathlib.Path(name);obj=obj if obj.is_absolute() else b/obj;obj=obj.resolve();assert obj.is_relative_to(b) and obj.is_file(),obj
  assert obj.read_bytes()[:4]==b'\x7fELF',obj;members.append(obj)
 assert len({m.name for m in members})==len(members),'duplicate flattened names'
 new=out/archive.name;new.unlink(missing_ok=True);subprocess.run(['ar','crsD',str(new),*(str(m) for m in members)],check=True)
 assert new.read_bytes()[:8]==b'!<arch>\n'
 receipt[archive.name]={'count':len(members),'sha256':hashlib.sha256(new.read_bytes()).hexdigest(),'bytes':new.stat().st_size,'members':{str(m.relative_to(b)):hashlib.sha256(m.read_bytes()).hexdigest() for m in members}}
 print(archive.name,len(members),new.stat().st_size,receipt[archive.name]['sha256'])
(out/'regular-archives.json').write_text(json.dumps(receipt,indent=2)+'\n')
