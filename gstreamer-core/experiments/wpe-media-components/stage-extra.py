from pathlib import Path
import sys,json,shutil
build,prefix=map(Path,sys.argv[1:3])
components=set(sys.argv[3:]); matched=set()
for k,v in json.loads((build/'meson-info/intro-installed.json').read_text()).items():
    f=Path(k); p=Path(v)
    # Headers, archives and upstream pkg metadata only; no host tools or scanner.
    keep=next((x for x in components if (p.name in [f'gst{x}.pc',f'libgst{x}.a',f'gstreamer-{x}-1.0.pc',f'libgst{x}-1.0.a'] or (p.suffix=='.h' and p.parent.name==x and '/gstreamer-1.0/gst/' in v))),None)
    if not keep or not f.exists(): continue
    dest=prefix/p.relative_to('/');dest.parent.mkdir(parents=True,exist_ok=True)
    if p.suffix=='.pc': dest.write_text(''.join(i for i in f.read_text().splitlines(keepends=True) if not i.startswith(('toolsdir=','typelibdir=','girdir=','pluginscannerdir=','libexecdir=','datadir='))))
    else: shutil.copy2(f,dest)
    matched.add(keep)
assert components==matched,(components,matched)
