#!/usr/bin/env bash
# Disposable ordinary native desktop test with distinct scoped Qt processes.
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
python3 "$DUNIT_OS_ROOT/tools/check_userspace_elf.py" "$elf"
mkdir "$out"
cp -a "$DUNIT_FIXTURE_OVERLAY" "$out/overlay"
cp -a "$DUNIT_FIXTURE_ISO_TREE" "$out/iso"
o="$out/overlay"
rm "$o/app/scoped_clipboard_source" "$o/app/scoped_clipboard_target"
rm -r "$o/system/share/dunit/apps/scoped_clipboard_source" "$o/system/share/dunit/apps/scoped_clipboard_target"
install -m755 "$elf" "$o/app/qt_clipboard_sender"
install -m755 "$elf" "$o/app/qt_clipboard_receiver"
mkdir "$o/system/share/dunit/apps/qt_clipboard_sender" "$o/system/share/dunit/apps/qt_clipboard_receiver"
cp "$here/sender.toml" "$o/system/share/dunit/apps/qt_clipboard_sender/dunit.toml"
cp "$here/receiver.toml" "$o/system/share/dunit/apps/qt_clipboard_receiver/dunit.toml"
python3 - "$o" <<'PY'
from pathlib import Path
import sys
o=Path(sys.argv[1])
for rel in ("assets/dwm/default.toml","system/share/dwm/default.toml"):
    p=o/rel; text=p.read_text()
    required=("scoped_clipboard_source","scoped_clipboard_target")
    if not all(name in text for name in required):raise RuntimeError("expected both old scoped fixture apps")
    p.write_text(text.replace(required[0],"qt_clipboard_sender").replace(required[1],"qt_clipboard_receiver"))
PY
python3 "$DUNIT_OS_ROOT/tools/pack_initrd.py" --profile minimal --userspace-dir "$DUNIT_NATIVE_BASE/build/userspace" --assets-dir "$DUNIT_OS_ROOT/assets" --config limine_dwm.conf --overlay-dir "$o" --out "$out/iso/boot/root-archive.bin"
xorriso -as mkisofs -b boot/limine/limine-bios-cd.bin -no-emul-boot -boot-load-size 4 -boot-info-table --efi-boot boot/limine/limine-uefi-cd.bin -efi-boot-part --efi-boot-image --protective-msdos-label "$out/iso" -o "$out/test.iso"
"$DUNIT_NATIVE_BASE/limine/limine" bios-install "$out/test.iso"
sha256sum "$elf" "$out/iso/boot/root-archive.bin" "$out/test.iso"
