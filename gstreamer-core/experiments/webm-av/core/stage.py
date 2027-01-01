#!/usr/bin/env python3
"""Stage only named public headers, the three static archives and their metadata."""
import json, shutil, sys
from pathlib import Path
w, dest = map(lambda s: Path(s).resolve(), sys.argv[1:])
if (dest/'system/lib/libgstreamer-1.0.a').exists(): raise SystemExit('refusing existing GStreamer stage')
allowed=set('''/system/lib/libgstreamer-1.0.a
/system/lib/libgstbase-1.0.a
/system/lib/gstreamer-1.0/libgstcoreelements.a
/system/lib/pkgconfig/gstreamer-1.0.pc
/system/lib/pkgconfig/gstreamer-base-1.0.pc
/system/lib/gstreamer-1.0/pkgconfig/gstcoreelements.pc'''.splitlines())
found=set()
for source,installed in json.loads((w/'build/meson-info/intro-installed.json').read_text()).items():
    loc=Path(installed); src=Path(source).resolve()
    if not src.is_relative_to(w): raise SystemExit(f'Unexpected build input: {source}')
    if installed not in allowed and not (loc.suffix=='.h' and str(loc.parent) in (
            '/system/include/gstreamer-1.0/gst','/system/include/gstreamer-1.0/gst/base')): continue
    t=dest/installed[1:]; t.parent.mkdir(parents=True,exist_ok=True)
    if loc.name=='gstreamer-1.0.pc':
        # No executables, introspection or scanner are installed for static plugins.
        unwanted=('toolsdir=','typelibdir=','girdir=','pluginscannerdir=','libexecdir=','datadir=')
        t.write_text(''.join(i for i in src.read_text().splitlines(keepends=True) if not i.startswith(unwanted)))
    else: shutil.copy2(src,t)
    found.add(installed)
if not allowed <= found: raise SystemExit(f'Missing expected files: {allowed-found}')
for h in ('gst/gst.h','gst/gstconfig.h','gst/gstenumtypes.h','gst/gstversion.h','gst/base/gstbasesink.h','gst/base/gstbasesrc.h'):
    assert (dest/'system/include/gstreamer-1.0'/h).is_file()
licenses=dest/'system/share/licenses/gstreamer-core'; licenses.mkdir(parents=True,exist_ok=True)
shutil.copy2(w/'src/COPYING', licenses/'COPYING')
