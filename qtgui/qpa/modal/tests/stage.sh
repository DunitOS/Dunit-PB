#!/usr/bin/env bash
# Replace only the declared test binary in an already qualified Stage5
# disposable desktop overlay; no installation or persistent config changes.
set -euo pipefail
: "${DUNIT_OS_ROOT:?DunitOS SDK checkout}"
: "${DUNIT_NATIVE_BASE:?native OS build with userspace and limine}"
: "${DUNIT_FIXTURE_OVERLAY:?qualified Stage5 multi_surface_witness overlay}"
: "${DUNIT_FIXTURE_ISO_TREE:?qualified Stage5 bootable desktop tree}"
[ "$#" -eq 2 ]
elf=$(realpath "$1")
out=$(realpath -m "$2")
[ ! -e "$out" ]
[ -z "$(find "$DUNIT_FIXTURE_OVERLAY" -type l -print -quit)" ]
[ "$(sha256sum "$DUNIT_FIXTURE_OVERLAY/app/gui_server" | cut -d' ' -f1)" = d52368e8ce6a5d1b1bc5abb73244b61b6f8aa1b94fa4ee77c5d744067cec2190 ]
[ "$(sha256sum "$DUNIT_FIXTURE_ISO_TREE/boot/kernel.elf" | cut -d' ' -f1)" = 02c81e1ead9a3184876a9768026ad4ce1d95723e756122070c74288ce0f00d1f ]
python3 "$DUNIT_OS_ROOT/tools/check_userspace_elf.py" "$elf"
mkdir "$out"
cp -a "$DUNIT_FIXTURE_OVERLAY" "$out/overlay"
cp -a "$DUNIT_FIXTURE_ISO_TREE" "$out/iso"
install -m755 "$elf" "$out/overlay/app/multi_surface_witness"
python3 "$DUNIT_OS_ROOT/tools/pack_initrd.py" --profile minimal --userspace-dir "$DUNIT_NATIVE_BASE/build/userspace" --assets-dir "$DUNIT_OS_ROOT/assets" --config limine_dwm.conf --overlay-dir "$out/overlay" --out "$out/iso/boot/root-archive.bin"
xorriso -as mkisofs -b boot/limine/limine-bios-cd.bin -no-emul-boot -boot-load-size 4 -boot-info-table --efi-boot boot/limine/limine-uefi-cd.bin -efi-boot-part --efi-boot-image --protective-msdos-label "$out/iso" -o "$out/test.iso"
"$DUNIT_NATIVE_BASE/limine/limine" bios-install "$out/test.iso"
sha256sum "$elf" "$out/iso/boot/root-archive.bin" "$out/test.iso"
