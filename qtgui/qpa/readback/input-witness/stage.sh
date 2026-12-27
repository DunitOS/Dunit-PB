#!/usr/bin/env bash
# Disposable ordinary native desktop test with one actual scrollable Qt Widgets surface.
set -euo pipefail
: "${DUNIT_OS_ROOT:?published scoped clipboard checkout}"
: "${DUNIT_NATIVE_BASE:?native OS stock minimal build with limine}"
: "${DUNIT_FIXTURE_OVERLAY:?qualified scoped clipboard desktop overlay}"
: "${DUNIT_FIXTURE_ISO_TREE:?qualified clipboard bootable tree}"
[ "$#" -eq 2 ]
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
elf=$(realpath "$1")
out=$(realpath -m "$2")
[ ! -e "$out" ]
[ -z "$(find "$DUNIT_FIXTURE_OVERLAY" -type l -print -quit)" ]
[ "$(sha256sum "$DUNIT_FIXTURE_OVERLAY/app/gui_server" | cut -d' ' -f1)" = de358716d30ca636146c7b1a169192433266ba19f0f6bbffaaab88b8abbffaeb ]
[ "$(sha256sum "$DUNIT_FIXTURE_ISO_TREE/boot/kernel.elf" | cut -d' ' -f1)" = 02c81e1ead9a3184876a9768026ad4ce1d95723e756122070c74288ce0f00d1f ]
[ "$(sha256sum "$elf" |cut -d' ' -f1)" = adf3ed0c6d57910f67835c8fc42e4f34302b569207510eda44815ec0c5b6449d ]
python3 "$DUNIT_OS_ROOT/tools/check_userspace_elf.py" "$elf"
mkdir "$out"
cp -a "$DUNIT_FIXTURE_OVERLAY" "$out/overlay"
cp -a "$DUNIT_FIXTURE_ISO_TREE" "$out/iso"
o="$out/overlay"
rm "$o/app/scoped_clipboard_source" "$o/app/scoped_clipboard_target"
rm -r "$o/system/share/dunit/apps/scoped_clipboard_source" "$o/system/share/dunit/apps/scoped_clipboard_target"
install -m755 "$elf" "$o/app/qt_physical_input"
mkdir "$o/system/share/dunit/apps/qt_physical_input"
cp "$here/app.toml" "$o/system/share/dunit/apps/qt_physical_input/dunit.toml"
python3 - "$o" <<'PY_CFG'
from pathlib import Path
import sys
o=Path(sys.argv[1])
for rel in ("assets/dwm/default.toml","system/share/dwm/default.toml"):
    p=o/rel; text=p.read_text()
    pair='"scoped_clipboard_source", "scoped_clipboard_target"'
    if text.count(pair)!=3:raise RuntimeError("expected exactly three scope fixture lists")
    p.write_text(text.replace(pair,'"qt_physical_input"').replace('application.scoped_clipboard_source','application.qt_physical_input'))
PY_CFG
python3 "$DUNIT_OS_ROOT/tools/pack_initrd.py" --profile minimal --userspace-dir "$DUNIT_NATIVE_BASE/build/userspace" --assets-dir "$DUNIT_OS_ROOT/assets" --config limine_dwm.conf --overlay-dir "$o" --out "$out/iso/boot/root-archive.bin"
xorriso -as mkisofs -b boot/limine/limine-bios-cd.bin -no-emul-boot -boot-load-size 4 -boot-info-table --efi-boot boot/limine/limine-uefi-cd.bin -efi-boot-part --efi-boot-image --protective-msdos-label "$out/iso" -o "$out/test.iso"
"$DUNIT_NATIVE_BASE/limine/limine" bios-install "$out/test.iso"
sha256sum "$elf" "$out/iso/boot/root-archive.bin" "$out/test.iso"
