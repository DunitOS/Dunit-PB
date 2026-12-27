#!/usr/bin/env bash
# Stage a disposable native desktop test, using exactly the previously tested
# ScreenCapability desktop kernel and compositor. No modification of their source.
set -euo pipefail
: "${SCREEN_CAPABILITY_STAGE:?ScreenCapability test base with OS, desktop-iso and desktop-overlay}"
: "${NATIVE_OS_BUILD:?existing native OS build with userspace and limine}"
[ "$#" -eq 2 ]
candidate=$(realpath "$1")
destination=$(realpath -m "$2")
base=$(realpath "$SCREEN_CAPABILITY_STAGE")
native=$(realpath "$NATIVE_OS_BUILD")
[ ! -e "$destination" ]
printf '%s  %s\n' \
   02c81e1ead9a3184876a9768026ad4ce1d95723e756122070c74288ce0f00d1f "$base/desktop-iso/boot/kernel.elf" \
   7f2c225aa70dee82b5a39132dee87409cbe288db1e5f393234f913171251a5ff "$base/desktop-overlay/app/gui_server" | sha256sum -c -
[ -z "$(find "$base/desktop-overlay" "$candidate/overlay" -type l -print -quit)" ]
mkdir "$destination"
cp -a "$base/desktop-overlay" "$destination/overlay"
cp -a "$base/desktop-iso" "$destination/iso"
o="$destination/overlay"
rm "$o/app/screen_info_fixture"
rm -r "$o/system/share/dunit/apps/screen_info_fixture"
cp -a "$candidate/overlay/." "$o/"
python3 - "$o" <<'PY'
from pathlib import Path
import sys
o=Path(sys.argv[1])
for rel in ("assets/dwm/default.toml", "system/share/dwm/default.toml"):
    p=o/rel; text=p.read_text()
    if "screen_info_fixture" not in text: raise RuntimeError("unexpected startup base")
    p.write_text(text.replace("screen_info_fixture","xaos").replace('"Screen Information Witness"','"XaoS"'))
PY
PYTHONPATH="$base/OS/tools" python3 - "$o" "$base/OS/abi/rights.abi" <<'PY'
from dunit_manifest import load_manifest
from pathlib import Path
import sys
o=Path(sys.argv[1])
print(load_manifest(o/"system/share/dunit/apps/xaos/dunit.toml",["xaos"],Path(sys.argv[2])))
PY
python3 "$base/OS/tools/pack_initrd.py" --profile minimal --userspace-dir "$native/build/userspace" --assets-dir "$base/OS/assets" --config limine_dwm.conf --overlay-dir "$o" --out "$destination/iso/boot/root-archive.bin"
xorriso -as mkisofs -b boot/limine/limine-bios-cd.bin -no-emul-boot -boot-load-size 4 -boot-info-table \
    --efi-boot boot/limine/limine-uefi-cd.bin -efi-boot-part --efi-boot-image --protective-msdos-label \
    "$destination/iso" -o "$destination/test.iso"
"$native/limine/limine" bios-install "$destination/test.iso"
sha256sum "$destination/iso/boot/kernel.elf" "$o/app/gui_server" "$o/app/xaos" "$destination/test.iso"
