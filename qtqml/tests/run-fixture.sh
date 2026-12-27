#!/usr/bin/env bash
set -euo pipefail
: "${QML_WORK:?}" "${MINIMAL_BASE:?qualified minimal OS build}" "${DUNIT_QEMU_DATA:?}" "${DUNIT_OS_ROOT:?}"
w=$(realpath "$QML_WORK"); base=$(realpath "$MINIMAL_BASE"); os=$(realpath "$DUNIT_OS_ROOT"); fixture=${QML_FIXTURE:-qjs_fixture}
case "$fixture" in qjs_fixture|qml_fixture) ;; *) exit 2;; esac
s="$w/native-stage-$fixture"
[ ! -e "$s" ]; mkdir -p "$s/overlay/app" "$s/iso/boot/limine" "$s/iso/EFI/BOOT"
printf '%s  %s\n' 02c81e1ead9a3184876a9768026ad4ce1d95723e756122070c74288ce0f00d1f "$base/build/kernel.elf" 93f7baf1bebf9ab824d6bcbc1281cb263f95dea2e2917f48d52ffcefb46375cc "$base/build/userspace/abi_test" | sha256sum -c -
cp "$w/native-fixture/$fixture" "$base/build/userspace/abi_test" "$s/overlay/app/"
sed '/module_path:.*installer-/d' "$os/limine_minimal.conf" > "$s/iso/boot/limine/limine.conf"
python3 "$os/tools/pack_initrd.py" --profile minimal --userspace-dir "$base/build/userspace" --assets-dir "$os/assets" --config "$os/limine_minimal.conf" --overlay-dir "$s/overlay" --out "$s/iso/boot/root-archive.bin"
cp "$base/build/kernel.elf" "$s/iso/boot/"
cp "$base/limine/"{limine-bios.sys,limine-bios-cd.bin,limine-uefi-cd.bin} "$s/iso/boot/limine/"
cp "$base/limine/BOOTX64.EFI" "$s/iso/EFI/BOOT/"
xorriso -as mkisofs -b boot/limine/limine-bios-cd.bin -no-emul-boot -boot-load-size 4 -boot-info-table --efi-boot boot/limine/limine-uefi-cd.bin --efi-boot-part --efi-boot-image --protective-msdos-label "$s/iso" -o "$s/test.iso"
"$base/limine/limine" bios-install "$s/test.iso"
mkdir "$s/run"
extra=()
if [ "$fixture" = qml_fixture ]; then extra+=(--require-marker "[QT-QJS] genuine QQmlComponent custom registered type and reactive property exact");fi
python3 "$os/tools/qemu_test.py" --iso "$s/test.iso" --accel tcg --cpus 2 --mem 512 \
 --cmd "exec /app/abi_test --launch-external /app/$fixture" \
 --require-marker '[QT-QJS] PASS arithmetic objects functions JSON regexp errors garbage collection' \
 --require-marker '[QT-QJS] worker joined cleanly' \
 --require-marker '[LAUNCH-STATE] ordinary external child Exit0' \
 --require-marker '[EXEC] /app/abi_test returned code=0' \
 --require-marker '[PROCESS-RUN] VFS handles clean' \
 --forbid-marker '[PANIC]' --forbid-marker '[USER-FAULT]' --forbid-marker '[QT-QJS] FAIL' --forbid-marker '[LAUNCH-STATE] FAIL' \
 --qemu-arg=-L --qemu-arg="$DUNIT_QEMU_DATA" --qemu-arg=-nic --qemu-arg=none \
 --qmp-transport stdio --workdir "$s/run" --timeout 120 --boot-timeout 80 --cmd-timeout 60 --post-boot-delay 4 --settle 4 "${extra[@]}"
