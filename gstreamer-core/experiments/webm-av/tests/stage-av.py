from pathlib import Path
import json,shutil,sys
build,prefix=map(lambda x:Path(x).resolve(),sys.argv[1:3])
components=set('allocators tag audio video pbutils riff app'.split())
libs={'libgst'+x+'-1.0.a' for x in components}|{'libgstapp.a','libgstopus.a','libgstmatroska.a','libgstvpx.a'}
pcs={'gstreamer-'+x+'-1.0.pc' for x in components}|{'gstapp.pc','gstopus.pc','gstvpx.pc','gstmatroska.pc'}
for fname,path in json.loads((build/'meson-info/intro-installed.json').read_text()).items():
    p=Path(path); f=Path(fname)
    keep=(p.suffix=='.h' and str(p.parent).startswith('/system/include/gstreamer-1.0/gst/') and p.parent.name in components) or p.name in pcs or p.name in libs
    if not keep or not f.exists(): continue
    t=prefix/path[1:]; t.parent.mkdir(parents=True,exist_ok=True)
    if t.suffix=='.pc':
        t.write_text(''.join(i for i in f.read_text().splitlines(keepends=True) if not i.startswith(('toolsdir=','typelibdir=','girdir=','pluginscannerdir=','libexecdir=','datadir='))))
    else: shutil.copy2(f,t)
