#!/bin/bash
# Ordinary user app witness on reconstructed native kernel/WM; no historical
# fixture substitutes. Pass actual app ELF, manifest, and destination directory.
set -euo pipefail
: "${DUNIT_OS_ROOT:?source for initrd packer}" "${DUNIT_NATIVE_BASE:?native base build}" "${DUNIT_TEMPLATE:?verified reconstructed boot template}"
[ "$#" -eq 3 ]; here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
elf=$(realpath "$1"); mode="$2"; out=$(realpath -m "$3"); [ ! -e "$out" ]
case "$mode" in ru|us) want_template=bbf50113759a592ed7d22382141f0dc061daf61495b86f8a8db8c184b4a86c84; manifest="$here/$mode.toml";; old-us) want_template=0ceeba6fa70b6bb1bf37efddaacce1c49241ebf519ee2e2036d25ee6a15cf549; manifest="$here/us.toml";; *) echo 'use ru, us or old-us' >&2; exit 2;; esac
[ "$(sha256sum "$elf"|cut -d' ' -f1)" = 9dd5a7d7346a0bd8bf792c8e569340df916fdcd84b8020ad3dc869f78bdc4673 ]
[ "$(sha256sum "$DUNIT_TEMPLATE/template.sha256"|cut -d' ' -f1)" = "$want_template" ]
python3 "$DUNIT_OS_ROOT/tools/check_userspace_elf.py" "$elf"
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
if [ "$mode" = ru ]; then
  ru="$DUNIT_OS_ROOT/assets/dwm/keyboard/ru.toml"
  [ "$(sha256sum "$ru"|cut -d' ' -f1)" = 7eeb883d5c161e75b75f808fbef90bddf1423b4a32e7696dbb2d4728766847db ]
  for rel in assets/dwm/default.toml system/share/dwm/default.toml; do
    printf '\n' >>"$o/$rel"; cat "$ru" >>"$o/$rel"
  done
fi
python3 "$DUNIT_OS_ROOT/tools/pack_initrd.py" --profile minimal --userspace-dir "$DUNIT_NATIVE_BASE/build/userspace" --assets-dir "$DUNIT_OS_ROOT/assets" --config limine_dwm.conf --overlay-dir "$o" --out "$out/iso/boot/root-archive.bin"
xorriso -as mkisofs -b boot/limine/limine-bios-cd.bin -no-emul-boot -boot-load-size 4 -boot-info-table --efi-boot boot/limine/limine-uefi-cd.bin -efi-boot-part --efi-boot-image --protective-msdos-label "$out/iso" -o "$out/test.iso"
"$DUNIT_NATIVE_BASE/limine/limine" bios-install "$out/test.iso"
sha256sum "$elf" "$out/iso/boot/kernel.elf" "$o/app/gui_server" "$out/iso/boot/root-archive.bin" "$o/system/share/dwm/default.toml" "$out/test.iso"
