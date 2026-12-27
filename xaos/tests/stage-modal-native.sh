#!/usr/bin/env bash
# Disposable exact Stage5 V3 desktop witness; never install into host or default OS.
set -euo pipefail
: "${DUNIT_OS_ROOT:?pinned public SDK checkout}"
: "${DUNIT_NATIVE_BASE:?qualified native OS build with userspace and limine}"
: "${DUNIT_FIXTURE_OVERLAY:?qualified native desktop fixture overlay (Peg-E Stage4)}"
: "${DUNIT_FIXTURE_ISO_TREE:?qualified bootable desktop ISO tree}"
: "${DUNIT_MODAL_WM:?exact production-equivalent V3 compositor ELF}"
[ "$#" -eq 2 ]
modal=$(realpath "$1")
out=$(realpath -m "$2")
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
[ ! -e "$out" ]
[ "$(git -C "$DUNIT_OS_ROOT" rev-parse HEAD)" = 9d918085ec4a407ab48611904bf700f1ffd8c858 ]
[ -z "$(find "$DUNIT_FIXTURE_OVERLAY" "$DUNIT_FIXTURE_ISO_TREE" "$modal/overlay" -type l -print -quit)" ]
printf '%s  %s\n' \
   02c81e1ead9a3184876a9768026ad4ce1d95723e756122070c74288ce0f00d1f "$DUNIT_FIXTURE_ISO_TREE/boot/kernel.elf" \
   d52368e8ce6a5d1b1bc5abb73244b61b6f8aa1b94fa4ee77c5d744067cec2190 "$DUNIT_MODAL_WM" \
   d3b1d427b37b674d79ac6545e35366bbc6b23ea331bfd8a898a12d48a8bc37b6 "$modal/overlay/app/xaos" \
   e9eecef9c000b383e285b40cc830f1500241ae54402c3bc22affd9e350355a9f "$here/modal-native-default.toml" | sha256sum -c -
python3 "$DUNIT_OS_ROOT/tools/check_userspace_elf.py" "$modal/overlay/app/xaos"
mkdir "$out"
cp -a "$DUNIT_FIXTURE_OVERLAY" "$out/overlay"
cp -a "$DUNIT_FIXTURE_ISO_TREE" "$out/iso"
# The exact observed baseline was the previous Peg-E native test stage.
# Only its known player and app manifest are removed from the disposable copy.
rm -f -- "$out/overlay/app/peg-e"
rm -rf -- "$out/overlay/system/share/dunit/apps/peg-e"
cp -a "$modal/overlay/." "$out/overlay/"
install -m755 "$DUNIT_MODAL_WM" "$out/overlay/app/gui_server"
install -m644 "$here/modal-native-default.toml" "$out/overlay/assets/dwm/default.toml"
install -m644 "$here/modal-native-default.toml" "$out/overlay/system/share/dwm/default.toml"
python3 "$DUNIT_OS_ROOT/tools/pack_initrd.py" --profile minimal --userspace-dir "$DUNIT_NATIVE_BASE/build/userspace" \
    --assets-dir "$DUNIT_OS_ROOT/assets" --config limine_dwm.conf --overlay-dir "$out/overlay" --out "$out/iso/boot/root-archive.bin"
xorriso -as mkisofs -b boot/limine/limine-bios-cd.bin -no-emul-boot -boot-load-size 4 -boot-info-table \
    --efi-boot boot/limine/limine-uefi-cd.bin -efi-boot-part --efi-boot-image --protective-msdos-label \
    "$out/iso" -o "$out/test.iso"
"$DUNIT_NATIVE_BASE/limine/limine" bios-install "$out/test.iso"
sha256sum "$out/overlay/app/xaos" "$out/overlay/app/gui_server" "$out/iso/boot/kernel.elf" "$out/iso/boot/root-archive.bin" "$out/test.iso"
