#!/usr/bin/env python3
"""Independent Pillow decode vs actual native QEMU framebuffer; ordinary trusted JPEG only."""
from pathlib import Path
from PIL import Image,ImageChops
import hashlib,json
p=Path(__file__).resolve().parent;r=p/'native-run-screen'; source=Image.open(p/'ppic-witness.jpg').convert('RGB'); assert source.size==(420,280)
colors=[source.getpixel((x,y)) for y in (70,210) for x in (70,210,350)]
def sha(x):return hashlib.sha256(x.read_bytes()).hexdigest()
def bounds(name):
    frame=Image.open(r/name).convert('RGB'); assert frame.size==(1920,1080)
    # Restrict to actual viewer's black content area, excluding WM/titlebar/tool row.
    found=[]
    for y in range(170,565):
        for x in range(301,939):
            v=frame.getpixel((x,y))
            if any(max(abs(a-b) for a,b in zip(v,c))<=12 for c in colors):found.append((x,y))
    assert found
    x0=min(x for x,y in found); y0=min(y for x,y in found)
    x1=max(x for x,y in found)+1;y1=max(y for x,y in found)+1
    return frame,(x0,y0,x1,y1)
base,b0=bounds('image-open.png');zoom,b1=bounds('zoom-clicked.png')
assert (b0[2]-b0[0],b0[3]-b0[1])==(420,280),b0
assert (b1[2]-b1[0],b1[3]-b1[1])==(525,350),b1
# The 1:1 screenshot is not an application-generated proof; compare every visible image sample.
crop=base.crop(b0); diff=ImageChops.difference(crop,source); extrema=diff.getextrema(); maxerr=max(hi for lo,hi in extrema)
# JPEG implementations may differ in rounding. Report actual error, require bounded difference.
assert maxerr<=6,extrema
# Verify all six color centers and two black marker centers through real scaling.
points=[(70,70),(210,70),(350,70),(70,210),(210,210),(350,210),(32,32),(387,252)]
samples=[]
for x,y in points:
    expected=source.getpixel((x,y)); xx=b1[0]+round((x+.5)*1.25-.5); yy=b1[1]+round((y+.5)*1.25-.5); actual=zoom.getpixel((xx,yy)); error=max(abs(a-b) for a,b in zip(expected,actual));assert error<=6,(x,y,actual,expected)
    samples.append({'source':[x,y], 'expected_rgb':expected,'screen':[xx,yy],'actual_rgb':actual,'max_error':error})
serial=(r/'serial.log').read_text(errors='replace');assert '[GUI-PRESENT] app=pineapple' in serial;assert '[GUI-EXIT] app=pineapple kind=0 code=0' in serial;assert 'clients=0 (spawn slot freed)' in serial;assert not any(x in serial for x in ['[USER-FAULT]','[PANIC]','application failed:'])
receipt={'status':'PASS narrow native trusted synthetic JPEG open and zoom', 'upstream_commit':'987bc76c537bb74961c6900d80de46069861ac9f','upstream_archive_sha256':sha(p/'pineapple-1.6.1.tar.gz'),'minimal_screen_patch_sha256':sha(p/'0001-screen-fallback.patch'),'elf_sha256':sha(p/'ppic-screen-fallback.elf'),'iso_sha256':sha(p/'native-stage-screen/test.iso'),'kernel_sha256':sha(p/'native-stage-screen/iso/boot/kernel.elf'),'wm_sha256':sha(p/'native-stage-screen/overlay/app/gui_server'),'source_jpeg_sha256':sha(p/'ppic-witness.jpg'), 'baseline_bounds':b0,'baseline_pixels_compared':420*280,'baseline_max_channel_error':maxerr,'zoom_bounds':b1,'zoom_scale':1.25,'zoom_samples':samples,'actual_input_sequence':['Ctrl+O','typed /assets/ppic-witness.jpg','Enter','click visible native image viewer magnifier plus 597,584','click DWM close 318,118'],'unqualified_attempt':'Ctrl+Shift+Equal had no observed zoom; click succeeded','native_exit':'Exit(0); reaped clients=0','serial_sha256':sha(r/'serial.log'),'screenshots':{f.name:sha(f) for f in r.glob('*.png')},'limitations':'x86_64 QEMU BIOS existing native reconstructed kernel/WM; network off, no general JPEG/PNG/SVG metadata, no file mutation, no frameless native parity, no ARM or physical hardware. Optional DBus/Exiv2 omitted. Existing ENOSYS diagnostics and QFileSystemWatcher/Qt input shortcut limitations remain.'}
(r/'receipt.json').write_text(json.dumps(receipt,indent=2)+'\n');print(json.dumps(receipt,indent=2))
