#!/bin/bash
# Ordinary user app witness on reconstructed native kernel/WM; no historical
# fixture substitutes. Pass actual app ELF, manifest, and destination directory.
set -euo pipefail
: "${DUNIT_OS_ROOT:?source for initrd packer}" "${DUNIT_NATIVE_BASE:?native base build}" "${DUNIT_TEMPLATE:?verified reconstructed boot template}"
[ "$#" -eq 3 ]; elf=$(realpath "$1"); manifest=$(realpath "$2"); out=$(realpath -m "$3"); [ ! -e "$out" ]
python3 "$DUNIT_OS_ROOT/tools/check_userspace_elf.py" "$elf"
(cd "$DUNIT_TEMPLATE"; sha256sum --quiet -c template.sha256)
case "${NOTEPAD_PROFILE:-strict}" in
  strict) expected_elf=b1a583781eb15d880544b96e31db18523c41ebb21ecdffa3ac6d49850d0c7cf0;;
  combined) expected_elf=2f7f84c6e5a31b1cb627a1bd5e7cf881e3a1559083d404f979e13851459a23b6;;
  *) exit 2;;
esac
printf '%s  %s\n' \
 "$expected_elf" "$elf" \
 eb598f1407338a7b0af5baf4ee99339a3a4be8af415016709d263c9080368e93 "$DUNIT_TEMPLATE/iso/boot/kernel.elf" \
 144394bcf72b9283959d65eb7a918889ea890a38971a03f080ac16a4247dc99a "$DUNIT_TEMPLATE/overlay/app/gui_server" | sha256sum -c -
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
: "${NOTEPAD_OVERLAY:?exact generated app overlay}" "${NOTEPAD_FIXTURE_TEXT:?local generated file}"
mkdir -p "$o/assets/icons" "$o/system/share/licenses"
cp "$NOTEPAD_OVERLAY/assets/icons/notepad.png" "$o/assets/icons/"
cp -a "$NOTEPAD_OVERLAY/system/share/licenses/notepad" "$o/system/share/licenses/"
printf '%s  %s\n' e2c2691ce6e5ce04abba8c5aacb02b2200b13c1b21a57bb9174ff9cb2133c1c4 "$NOTEPAD_FIXTURE_TEXT" | sha256sum -c -
cp "$NOTEPAD_FIXTURE_TEXT" "$o/assets/notepad-test.txt"
python3 "$DUNIT_OS_ROOT/tools/pack_initrd.py" --profile minimal --userspace-dir "$DUNIT_NATIVE_BASE/build/userspace" --assets-dir "$DUNIT_OS_ROOT/assets" --config limine_dwm.conf --overlay-dir "$o" --out "$out/iso/boot/root-archive.bin"
xorriso -as mkisofs -b boot/limine/limine-bios-cd.bin -no-emul-boot -boot-load-size 4 -boot-info-table --efi-boot boot/limine/limine-uefi-cd.bin -efi-boot-part --efi-boot-image --protective-msdos-label "$out/iso" -o "$out/test.iso"
"$DUNIT_NATIVE_BASE/limine/limine" bios-install "$out/test.iso"
sha256sum "$elf" "$out/iso/boot/kernel.elf" "$o/app/gui_server" "$out/iso/boot/root-archive.bin" "$o/system/share/dwm/default.toml" "$out/test.iso"
