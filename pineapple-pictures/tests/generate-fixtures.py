#!/usr/bin/env python3
"""Generate ordinary benign local JPEG and rasterize original upstream app icon."""
from PIL import Image,ImageDraw
from pathlib import Path
import sys
if len(sys.argv)!=3:raise SystemExit('usage: generate-fixtures.py <extracted official app source> <fresh test work directory>')
source,out=map(Path,sys.argv[1:]);out.mkdir(parents=True,exist_ok=True)
im=Image.new('RGB',(420,280)); d=ImageDraw.Draw(im)
colors=[(230,18,35),(22,218,58),(248,224,20),(26,202,234),(212,20,196),(248,248,248)]
for i,rgb in enumerate(colors):
    x=(i%3)*140;y=(i//3)*140;d.rectangle((x,y,x+139,y+139),fill=rgb)
d.rectangle((20,20,44,44),fill=(0,0,0));d.rectangle((375,240,399,264),fill=(0,0,0))
im.save(out/'ppic-witness.jpg',quality=98,subsampling=0,optimize=False)
ico=Image.open(source/'assets/icons/app-icon.ico').convert('RGBA').resize((64,64),Image.Resampling.LANCZOS);ico.save(out/'pineapple.png')
