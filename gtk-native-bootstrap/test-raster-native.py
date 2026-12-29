#!/usr/bin/env python3
"""Reproducible, isolated current Dunit desktop raster receipt fixture.
Provide the source OS checkout and exact built kernel/init/compositor/peer/witness,
plus an existing Limine boot template and local QEMU firmware directory.
This does not test upstream GTK widgets or change any OS checkout.
"""
import argparse,hashlib,json,pathlib,re,shutil,struct,subprocess,sys
p=argparse.ArgumentParser()
for key in ('os-root','kernel','init','gui-server','gui-shbuf-peer','witness','limine-tree','qemu-data','workdir'):
    p.add_argument('--'+key,type=pathlib.Path,required=True)
a=p.parse_args();os=a.os_root.resolve(); assets=os/'assets'; out=a.workdir.resolve();out.mkdir(parents=True,exist_ok=False)
receipt=json.loads((pathlib.Path(__file__).parent/'native-proof.json').read_text())
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
for label,file in [('kernel',a.kernel),('init',a.init),('gui_server',a.gui_server),('gui_shbuf_peer',a.gui_shbuf_peer),('witness',a.witness)]:
    if sha(file)!=receipt['hashes'][label]:raise SystemExit('Exact receipt artifact mismatch: '+label)
entries={}
def add(vfs,src):entries[vfs]=src.read_bytes()
for name,src in [('init',a.init),('gui_server',a.gui_server),('gui_shbuf_peer',a.gui_shbuf_peer),('raster_witness',a.witness)]:add('/app/'+name,src)
add('/system/services/gui-server.toml',os/'services/gui-server.toml');add('/assets/exec-path',assets/'exec-path');entries['/system/share/dunit-image.json']=(json.dumps({'name':'gtk-native-raster-fixture','desktop':True,'toolchain':False})+'\n').encode()
entries['/system/share/dunit/apps/raster_witness/dunit.toml']=b'''schema_version = 1\n[application]\nid = "raster_witness"\nname = "Cairo native raster witness"\nkind = "gui"\nbinary = "raster_witness"\nicon = "/assets/icons/breeze/gui_stat.rgba"\ncapabilities = []\n'''
config=(assets/'dwm/default.toml').read_text().replace('icon_theme = "breeze-round-chameleon-dark"','icon_theme = "breeze"');config=re.sub(r'(?ms)^\[application\.[^\n]+\]\n.*?(?=^\[|\Z)','',config)
for section in ['dock','launcher','startup']:
    config,n=re.subn(r'(?ms)(^\['+section+r'\]\n).*?(?=^\[|\Z)',lambda m:m.group(1)+'entries = ["raster_witness"]\n\n',config);assert n==1
config,n=re.subn(r'(?ms)^\[rules\.calculator\]\n.*?(?=^\[|\Z)','',config);assert n==1
entries['/system/share/dwm/default.toml']=config.encode();entries['/assets/dwm/default.toml']=config.encode();add('/system/share/dwm/session.toml',assets/'dwm/session.toml')
for base in [assets/'dwm',assets/'fonts',assets/'icons/breeze']:
    for f in base.rglob('*'):
        if f.is_file() and f!=assets/'dwm/default.toml':add('/assets/'+f.relative_to(assets).as_posix(),f)
for rel in ['wallpapers/iris-dark.jpg','images/logo.rgba','icons/breeze/gui_stat.rgba']:add('/assets/'+rel,assets/rel)
raw=bytearray(b'DUNITRD1'+struct.pack('<I',len(entries)))
for path,data in sorted(entries.items()):
    name=path.encode();raw.extend(struct.pack('<II',len(name),len(data)));raw.extend(name);raw.extend(data)
tree=out/'iso-tree';tree.mkdir();shutil.copytree(a.limine_tree/'boot',tree/'boot',dirs_exist_ok=True);shutil.copy2(a.kernel,tree/'boot/kernel.elf');rd=tree/'boot/root-archive.bin';rd.write_bytes(raw)
assert sha(rd)==receipt['hashes']['initrd'],'fixture source/assets drift'
(tree/'boot/limine/limine.conf').write_text('timeout: 0\n/Dunit GTK native raster fixture\n    protocol: limine\n    kernel_path: boot():/boot/kernel.elf\n    module_path: boot():/boot/root-archive.bin\n    resolution: 1024x768x32\n    kaslr: no\n')
iso=out/'raster-gui.iso';subprocess.run(['xorriso','-as','mkisofs','-b','boot/limine/limine-bios-cd.bin','-no-emul-boot','-boot-load-size','4','-boot-info-table','-r','-J','-o',str(iso),str(tree)],check=True)
def key(*keys):return {'execute':'send-key','arguments':{'keys':[{'type':'qcode','data':k} for k in keys],'hold-time':80}}
def capture(phase):return {'execute':'screendump','arguments':{'filename':str(out/f'{phase}.ppm')}}
def wait(marker,timeout):return {'wait_marker':marker,'timeout':timeout}
required=['[GUI] launching /app/init','gui_server: desktop ready','GDK_RASTER_PRESENT_PASS','GDK_RASTER_INPUT kind=12 value=4','GDK_RASTER_RESIZE size=','GDK_RASTER_INPUT_CLOSE_PASS','gui_server: reaped client pid=','[GUI-EXIT] app=raster_witness kind=0 code=0','gui_server: cross-process shared buffer OK']
forbidden=['[PANIC]','[USER-FAULT]','gui_server: FAIL','gui_server: shell rejected','gui_server: boot shell rejected','GDK_RASTER_CONNECT_ERROR','GDK_RASTER_CREATE_ERROR','GDK_RASTER_PRESENT_ERROR']
actions=[wait('GDK_RASTER_PRESENT_PASS',90),{'delay_ms':1200},capture('present'),key('a'),wait('GDK_RASTER_INPUT kind=12 value=4',15),key('meta_l','m'),wait('GDK_RASTER_RESIZE size=',20),{'delay_ms':750},capture('resized'),key('meta_l','q'),wait('GDK_RASTER_INPUT_CLOSE_PASS',15),wait('gui_server: reaped client pid=',15),{'delay_ms':750},capture('closed')]
markerfile=out/'markers.json';markerfile.write_text(json.dumps({'run':{'actions':actions},'required':required,'forbidden':forbidden},indent=2))
with (out/'result.json').open('w') as log:
    subprocess.run([sys.executable,str(os/'tools/qemu_test.py'),'--iso',str(iso),'--workdir',str(out/'qemu'),'--qmp-transport','stdio','--qemu-arg=-L','--qemu-arg='+str(a.qemu_data.resolve()),'--mem','1024','--ready-marker','gui_server: desktop ready','--boot-timeout','120','--timeout','200','--markers-file',str(markerfile),'--json'],stdout=log,check=True)
result=json.loads((out/'result.json').read_text());assert result['ok'] and not result['missing_markers'] and not result['forbidden_hits']
for row in receipt['screenshots']:
    f=out/(row['phase']+'.ppm');magic,wh,scale,body=f.read_bytes().split(b'\n',3);width,height=map(int,wh.split());assert magic==b'P6' and scale==b'255' and len(body)==width*height*3
    coords=[(i//3%width,i//3//width) for i in range(0,len(body),3) if body[i:i+3]==b'\x33\xcc\x66'];bounds=None if not coords else [min(x for x,y in coords),min(y for x,y in coords),max(x for x,y in coords),max(y for x,y in coords)]
    assert len(coords)==row['exact_rgb_33cc66_pixels'] and bounds==row['bounds'],(row['phase'],len(coords),bounds)
    print(row['phase'],len(coords),bounds)
print('NATIVE_RASTER_GUI_PASS (not GTK widget runtime)')
