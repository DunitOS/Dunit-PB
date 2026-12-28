#!/bin/bash
# Reconstruct a disposable native x86 desktop boot tree from real built artifacts;
# source hashes and every copied executable are recorded separately.
set -euo pipefail
: "${DUNIT_NATIVE_BASE:?old ordinary kernel source/build}" "${DUNIT_WM_ROOT:?scoped WM source/build}"
[ "$#" -eq 1 ]; out=$(realpath -m "$1"); [ ! -e "$out" ]; mkdir -p "$out/overlay/app" "$out/overlay/assets" "$out/overlay/system/services" "$out/overlay/system/share/dwm" "$out/iso/boot/limine" "$out/iso/EFI/BOOT"
o="$out/overlay"; i="$out/iso"; b="$DUNIT_NATIVE_BASE"; w="$DUNIT_WM_ROOT"
t="$b/userspace/system_apps/dsh/target/x86_64-unknown-none/release"
install -m755 "$t/init" "$o/app/init"
install -m755 "$t/gui_shbuf_peer" "$o/app/gui_shbuf_peer"
install -m755 "$w/userspace/system_apps/gui_server/target/x86_64-unknown-none/release/gui_server" "$o/app/gui_server"
install -m644 "$b/services/gui-server.toml" "$o/system/services/gui-server.toml"
a="$w/assets"; for rel in dwm fonts wallpapers; do cp -a "$a/$rel" "$o/assets/$rel"; done
mkdir -p "$o/assets/icons" "$o/assets/images" "$o/assets/icons/chameleon"
cp "$a/icons/monitor.rgba" "$o/assets/icons/monitor.rgba"
cp "$a/images/logo.rgba" "$o/assets/images/logo.rgba"
for f in breeze-round-chameleon-light.zip breeze-round-chameleon-dark.zip chameleon-symbolic-dark.zip aliases.toml catalog.json catalog.tsv sources.json; do cp "$a/icons/chameleon/$f" "$o/assets/icons/chameleon/$f"; done
for rel in apps widgets; do cp -a "$a/dwm/$rel" "$o/system/share/dwm/$rel"; done
cp "$a/dwm/session.toml" "$o/system/share/dwm/session.toml"
# This is a new, ordinary user session, not a reconstruction of removed
# historical clipboard fixtures. The per-app staging script supplies the profile.
rm "$o/assets/dwm/default.toml"
install -m644 "$b/build/kernel.elf" "$i/boot/kernel.elf"
for f in limine-bios.sys limine-bios-cd.bin limine-uefi-cd.bin; do cp "$b/limine/$f" "$i/boot/limine/$f"; done
cp "$b/limine/BOOTX64.EFI" "$i/EFI/BOOT/BOOTX64.EFI"
# The ordinary disposable initrd has no disk installer payload.
sed '/module_path:.*installer-esp.img/d;/module_path:.*installer-bios.bin/d' "$b/limine_dwm.conf" > "$i/boot/limine/limine.conf"
cp "$b/assets/boot/limine.png" "$i/boot/limine.png"
python3 "$w/tools/check_userspace_elf.py" "$o/app/"{init,gui_shbuf_peer,gui_server}
(cd "$out"; find overlay iso -type f -print0 | sort -z | xargs -0 sha256sum > template.sha256)
sha256sum "$i/boot/kernel.elf" "$o/app/"{init,gui_shbuf_peer,gui_server}

[ "$(sha256sum "$out/template.sha256"|cut -d' ' -f1)" = 0ceeba6fa70b6bb1bf37efddaacce1c49241ebf519ee2e2036d25ee6a15cf549 ]
