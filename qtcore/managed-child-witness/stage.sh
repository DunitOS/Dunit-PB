#!/bin/bash
# Ordinary user app witness on reconstructed native kernel/WM; no historical
# fixture substitutes. Pass actual app ELF, manifest, and destination directory.
set -euo pipefail
: "${DUNIT_OS_ROOT:?source for initrd packer}" "${DUNIT_NATIVE_BASE:?native base build}" "${DUNIT_TEMPLATE:?verified reconstructed boot template}"
[ "$#" -eq 3 ]; elf=$(realpath "$1"); manifest=$(realpath "$2"); out=$(realpath -m "$3"); [ ! -e "$out" ]
[ "$(sha256sum "$elf"|cut -d' ' -f1)" = b2a75fab891fbffc2d8917d64fd2620b340983e1e421d6b9c4834c6838ad06e9 ]
[ "$(sha256sum "$DUNIT_CHILD_ELF"|cut -d' ' -f1)" = 60c7576f266a8fcdd1b5e9402a16ef1688b2d19f622745dac4d4e0442a171f2a ]
[ "$(sha256sum "$DUNIT_TEMPLATE/template.sha256"|cut -d' ' -f1)" = 0ceeba6fa70b6bb1bf37efddaacce1c49241ebf519ee2e2036d25ee6a15cf549 ]
python3 "$DUNIT_OS_ROOT/tools/check_userspace_elf.py" "$elf" "$DUNIT_CHILD_ELF"
(cd "$DUNIT_TEMPLATE"; sha256sum --quiet -c template.sha256)
mkdir "$out"; cp -a "$DUNIT_TEMPLATE/overlay" "$DUNIT_TEMPLATE/iso" "$out/"; o="$out/overlay"
python3 - "$elf" "$manifest" "$o" <<'PY'
import pathlib,sys,tomllib,shutil,re
elf,manifest,o=map(pathlib.Path,sys.argv[1:]); app=tomllib.loads(manifest.read_text())["application"]
a=app["id"]; binary=app["binary"]
assert re.fullmatch(r"[A-Za-z0-9_-]+", a) and re.fullmatch(r"[A-Za-z0-9_-]+",binary)
assert app["kind"]=="gui"
p=o/"app"/binary; assert not p.exists();shutil.copyfile(elf,p);p.chmod(0o755)
p=o/"system/share/dunit/apps"/a;p.mkdir(parents=True);shutil.copyfile(manifest,p/"dunit.toml")
# Stock theme tokens/resources and one installed ordinary application; no
# synthetic client geometry or desktop test mode. QMP obtains actual geometry.
text=f'''[meta]
schema_version=2
[theme]
close="#FF5F57"
minimize="#FFBD2E"
maximize="#28C840"
[layout]
traffic_lights=true
title_h=32
max_windows=8
[effects]
anim=false
[desktop]
wallpaper="/assets/wallpapers/iris-dark.jpg"
icon_theme="breeze-round-chameleon-dark"
font="/assets/fonts/DejaVuSans.ttf"
sdk_theme="/assets/dwm/sdk/iris/dark.dss"
logo="/assets/images/logo.rgba"
[widgets]
enabled=false
[notifications]
enabled=false
[session]
restore=false
[workspaces]
count=1
[startup]
entries=["{a}"]
self_test=false
[dock]
entries=["{a}"]
[launcher]
entries=["{a}"]
[application.{a}]
name="{app['name']}"
label="APP"
'''
for rel in ('assets/dwm/default.toml','system/share/dwm/default.toml'):(o/rel).write_text(text)
PY
cp "$DUNIT_CHILD_ELF" "$o/app/qprocess_child"; chmod 755 "$o/app/qprocess_child"
python3 "$DUNIT_OS_ROOT/tools/pack_initrd.py" --profile minimal --userspace-dir "$DUNIT_NATIVE_BASE/build/userspace" --assets-dir "$DUNIT_OS_ROOT/assets" --config limine_dwm.conf --overlay-dir "$o" --out "$out/iso/boot/root-archive.bin"
xorriso -as mkisofs -b boot/limine/limine-bios-cd.bin -no-emul-boot -boot-load-size 4 -boot-info-table --efi-boot boot/limine/limine-uefi-cd.bin -efi-boot-part --efi-boot-image --protective-msdos-label "$out/iso" -o "$out/test.iso"
"$DUNIT_NATIVE_BASE/limine/limine" bios-install "$out/test.iso"
sha256sum "$elf" "$out/iso/boot/kernel.elf" "$o/app/gui_server" "$out/iso/boot/root-archive.bin" "$o/system/share/dwm/default.toml" "$out/test.iso"
