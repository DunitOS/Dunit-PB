#!/usr/bin/env bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${CONTROLS_WORK:?}" "${DUNIT_OS_ROOT:?}" "${CONTROLS_STAGE:?new stage}" "${GUI_TEMPLATE:?qualified GUI stage with overlay and iso}" "${MINIMAL_BASE:?qualified minimal OS build}" "${DUNIT_WM_ELF:?exact Stage5 V3}"
w=$(realpath "$CONTROLS_WORK"); os=$(realpath "$DUNIT_OS_ROOT"); t=$(realpath "$GUI_TEMPLATE"); base=$(realpath "$MINIMAL_BASE")
s=$(realpath -m "$CONTROLS_STAGE"); [ ! -e "$s" ]
printf '%s  %s\n' de358716d30ca636146c7b1a169192433266ba19f0f6bbffaaab88b8abbffaeb "$DUNIT_WM_ELF" | sha256sum -c -
mkdir -p "$s/overlay/app" "$s/overlay/system/share/dunit/apps/qt_controls_fixture" "$s/iso/boot"
cp -a "$t/overlay/assets" "$s/overlay/"
cp -a "$t/overlay/system/share/dwm" "$s/overlay/system/share/"
cp -a "$t/overlay/system/services" "$s/overlay/system/"
cp "$t/overlay/app/init" "$t/overlay/app/gui_shbuf_peer" "$s/overlay/app/"
cp "$DUNIT_WM_ELF" "$s/overlay/app/gui_server"
cp "$w/controls-fixture/qt_controls_fixture" "$s/overlay/app/"
cp "$here/dunit.toml" "$s/overlay/system/share/dunit/apps/qt_controls_fixture/"
cp "$here/test-config.toml" "$s/overlay/system/share/dwm/default.toml"
cp "$t/iso/boot/kernel.elf" "$t/iso/boot/limine.png" "$s/iso/boot/"
cp -a "$t/iso/boot/limine" "$s/iso/boot/"
cp -a "$t/iso/EFI" "$s/iso/"
python3 "$os/tools/pack_initrd.py" --profile minimal --userspace-dir "$base/build/userspace" --assets-dir "$os/assets" --config "$s/iso/boot/limine/limine.conf" --overlay-dir "$s/overlay" --out "$s/iso/boot/root-archive.bin"
xorriso -as mkisofs -b boot/limine/limine-bios-cd.bin -no-emul-boot -boot-load-size 4 -boot-info-table --efi-boot boot/limine/limine-uefi-cd.bin --efi-boot-part --efi-boot-image --protective-msdos-label "$s/iso" -o "$s/test.iso"
"$base/limine/limine" bios-install "$s/test.iso"
