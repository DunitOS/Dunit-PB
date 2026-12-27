#!/usr/bin/env bash
# Disposable ordinary native desktop test, using exact published title WM.
set -euo pipefail
: "${DUNIT_OS_ROOT:?published title integration checkout}"
: "${DUNIT_NATIVE_BASE:?native OS stock minimal build with limine}"
: "${DUNIT_FIXTURE_OVERLAY:?qualified title desktop overlay}"
: "${DUNIT_FIXTURE_ISO_TREE:?qualified title bootable tree}"
: "${DUNIT_OLD_FIXTURE:?old ordinary test app ID in provided overlay}"
[[ "$DUNIT_OLD_FIXTURE" =~ ^[a-z][a-z0-9_-]{0,63}$ ]]
[ "$#" -eq 2 ]
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
elf=$(realpath "$1")
out=$(realpath -m "$2")
[ ! -e "$out" ]
[ -z "$(find "$DUNIT_FIXTURE_OVERLAY" -type l -print -quit)" ]
[ "$(sha256sum "$DUNIT_FIXTURE_OVERLAY/app/gui_server" | cut -d' ' -f1)" = 6ee4d3013a46a743036aef69355fc42fc93d827d08d5d2a2d8a9cb7313451cf5 ]
[ "$(sha256sum "$DUNIT_FIXTURE_ISO_TREE/boot/kernel.elf" | cut -d' ' -f1)" = 02c81e1ead9a3184876a9768026ad4ce1d95723e756122070c74288ce0f00d1f ]
python3 "$DUNIT_OS_ROOT/tools/check_userspace_elf.py" "$elf"
mkdir "$out"
cp -a "$DUNIT_FIXTURE_OVERLAY" "$out/overlay"
cp -a "$DUNIT_FIXTURE_ISO_TREE" "$out/iso"
o="$out/overlay"
rm "$o/app/$DUNIT_OLD_FIXTURE"
rm -r "$o/system/share/dunit/apps/$DUNIT_OLD_FIXTURE"
install -m755 "$elf" "$o/app/qt_filedialog_witness"
mkdir "$o/system/share/dunit/apps/qt_filedialog_witness"
cp "$here/dunit.toml" "$o/system/share/dunit/apps/qt_filedialog_witness/"
python3 - "$o" "$DUNIT_OLD_FIXTURE" <<'PY'
from pathlib import Path
import sys
o=Path(sys.argv[1]);old=sys.argv[2]
for rel in ("assets/dwm/default.toml","system/share/dwm/default.toml"):
    p=o/rel; text=p.read_text()
    if old not in text:raise RuntimeError("expected old test app not found")
    p.write_text(text.replace(old,"qt_filedialog_witness"))
PY
python3 "$DUNIT_OS_ROOT/tools/pack_initrd.py" --profile minimal --userspace-dir "$DUNIT_NATIVE_BASE/build/userspace" --assets-dir "$DUNIT_OS_ROOT/assets" --config limine_dwm.conf --overlay-dir "$o" --out "$out/iso/boot/root-archive.bin"
xorriso -as mkisofs -b boot/limine/limine-bios-cd.bin -no-emul-boot -boot-load-size 4 -boot-info-table --efi-boot boot/limine/limine-uefi-cd.bin -efi-boot-part --efi-boot-image --protective-msdos-label "$out/iso" -o "$out/test.iso"
"$DUNIT_NATIVE_BASE/limine/limine" bios-install "$out/test.iso"
sha256sum "$elf" "$out/iso/boot/root-archive.bin" "$out/test.iso"
