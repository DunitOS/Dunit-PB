"""Create only expected, empty intermediate MOC includes under the build tree."""
import json,sys
from pathlib import Path
w=Path(sys.argv[1]).resolve(); b=w/'build/src'
for sub in ('quicklayouts','quicktemplates','quickcontrolsimpl','quickcontrols'):
    for p in (b/sub).rglob('AutogenInfo.json'):
        data=json.loads(p.read_text())
        for path in data.get('MOC_INCLUDES',[]):
            v=Path(path)
            if v.is_relative_to(b) and not v.exists():
                if (w/'source/src'/v.relative_to(b)).is_dir() or str(v).endswith('_autogen/include'):
                    v.mkdir(parents=True,exist_ok=True)
        root=p.parent.parent.parent; name=p.parent.name.removesuffix('_autogen.dir')
        (root/(name+'_autogen')/'include').mkdir(parents=True,exist_ok=True)
