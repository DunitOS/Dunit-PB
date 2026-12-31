#!/usr/bin/env bash
# Genuine corrected libgpg-error selected static witness, host metadata only.
set -euo pipefail
ROOT=$(realpath "$1")
OUT=$(realpath -m "$2")
HERE=$(cd -- "$(dirname -- "$0")" && pwd -P)
S="$ROOT/.browser-work/sdk"
case "$OUT/" in "$S/"*) ;; *) echo 'output must be an isolated fresh SDK scratch directory' >&2; exit 1;; esac
test ! -e "$OUT"; mkdir -p "$OUT"
T="$S/full-wpe-assembly-work/shared-toolchain"; P="$S/full-wpe-assembly-work/prefix-modern-candidate-tasn1"; L="$S/llvm-host/llvm/LLVM-23.1.5-Linux-X64/bin"; N="$S/gpg-error-selected-strong-lock-candidate/stage/system"
check() { printf '%s  %s\n' "$1" "$2" | sha256sum -c -; }
check d16e7ab131b20e1a0d403978aa3cc111ffdf4378564f4fc7dd023e6de35545ab "$HERE/gpgrt-lock-witness.c"
check 33200ffdecd7ea356cc702695b46d878c70ab7c6ebd6eec3ded3752c07dc48c8 "$N/lib/libgpg-error.a"
check 82c0258212edc703d0a93514bd611f96ede3965fb411cca9bf7db9dd241d88b4 "$N/include/gpg-error.h"
check 82c0258212edc703d0a93514bd611f96ede3965fb411cca9bf7db9dd241d88b4 "$N/include/gpgrt.h"
check eb29b923b8aa88ef19c141c26805a790a09a7e25929e4aa4237f76b35d2fcd53 "$S/sysroot-strict-sdk/lib/libc.a"
check 0bf7d10e84d9503a9790717c993f6b0a3da8e664c4b95afe1ac8b1c80288f9a1 "$S/sysroot-strict-sdk/lib/crt1.o"
check 00741e79ec4076ba78d36f47ad34875a22d744bd587dcdf2dc40ecd898211826 "$S/sysroot-strict-sdk/lib/crti.o"
check 8ed7acba3a8365b6a7290bf6d3e220185c538961dbb1118e170d7699789d832d "$S/sysroot-strict-sdk/lib/crtn.o"
check 510e2761d5daef95e1471638cc59062e848461755715c26cb8be0c2113fb8030 "$S/runtime/packages/builtins/libclang_rt.builtins-x86_64.a"
check 841e8c90de05bedb7cc0bb41ecb669f7ad15be08a982266d1eb9749ed07354fa "$T/driver.py"
check 2033aa32d783adec2a3d30a5d9229b60d9a7594ad73e19e87c3fd2b5ed21a9c2 "$L/clang"
check 6f4b80ec87e2f2aca80a90564b0cbff2e223ba95cba1c8a40f288ae4e74f6337 "$L/ld.lld"
check 85ecd05b6e9845851bf5444b480326281fb1484d3e4646742a50aaea612c4ef3 "$S/sysroot-strict-sdk/include/pthread.h"
check f1574ec543bc9e810f7369a0e50290d51f5b7b57082eedc41db5060ff3b9c0a6 "$S/sysroot-strict-sdk/include/time.h"
check a461912e4058202de8ec414cbd67e04a84965bbff9aff61523bd3baf090b217d "$S/sysroot-strict-sdk/include/errno.h"
check e416bc169c1b650e076789590f82f992ef6fba445820d567ca37078bffb5d149 "$ROOT/dunit-os/tools/check_userspace_elf.py"
cp "$N/lib/libgpg-error.a" "$OUT/libgpg-error.a"
check 33200ffdecd7ea356cc702695b46d878c70ab7c6ebd6eec3ded3752c07dc48c8 "$OUT/libgpg-error.a"
export DUNIT_WPE_PREFIX="$P" DUNIT_WPE_BUILD_ROOT="$OUT" DUNIT_SHARED_RUNTIME="$T/runtime-pic"
"$T/target-cc" -v -std=c17 -O2 -Wall -Wextra -Werror -fPIC -ffunction-sections -fdata-sections -I"$N/include" -c "$HERE/gpgrt-lock-witness.c" -o "$OUT/gpgrt-lock-witness.o" > "$OUT/compile.log" 2>&1
check 418ae038d1323c59e68e0820357c74e1dee1f3a21040f5ef8ed8f57040d5f5cc "$OUT/gpgrt-lock-witness.o"
"$T/target-cc" -v -static -Wl,--gc-sections -Wl,--disable-new-dtags -Wl,-Map,"$OUT/gpgrt-lock-witness.map" "$OUT/gpgrt-lock-witness.o" "$OUT/libgpg-error.a" -o "$OUT/gpgrt-lock-witness.elf" > "$OUT/link.log" 2>&1
check 99a0dd1c71561bc97b7e2c789f9f0db32a3f02d3ff68bd0a144e3e7908a7cb63 "$OUT/gpgrt-lock-witness.elf"
python3 "$ROOT/dunit-os/tools/check_userspace_elf.py" "$OUT/gpgrt-lock-witness.elf" | tee "$OUT/elf-check.log"
"$L/llvm-nm" -A --undefined-only "$OUT/libgpg-error.a" | grep 'posix-lock.o' > "$OUT/posix-lock-undefined.log"
! grep -F 'pthread_cancel' "$OUT/posix-lock-undefined.log"
for m in init lock trylock unlock destroy; do grep -E " U pthread_mutex_$m\$" "$OUT/posix-lock-undefined.log"; done
"$L/llvm-nm" -u "$OUT/gpgrt-lock-witness.elf" > "$OUT/elf-undefined.log"
! grep -E 'pthread_cancel|pthread_mutex_' "$OUT/elf-undefined.log"
"$L/llvm-objdump" --disassemble-symbols=_gpgrt_lock_lock,_gpgrt_lock_trylock,_gpgrt_lock_unlock "$OUT/gpgrt-lock-witness.elf" > "$OUT/actual-branch.log"
for m in lock trylock unlock; do grep -E "callq.*<pthread_mutex_$m>" "$OUT/actual-branch.log"; done
! grep -F 'pthread_cancel' "$OUT/gpgrt-lock-witness.map"
mkdir -p "$OUT/overlay/app"
cp "$OUT/gpgrt-lock-witness.elf" "$OUT/overlay/app/gpgrt_lock_witness"
cp "$HERE/corrected-native/markers.json" "$OUT/markers.json"
check d44306f9b0ed423b94703ddfcf29a986da50f7f2df37cdaa6f1ac9db3837930a "$OUT/markers.json"
check 99a0dd1c71561bc97b7e2c789f9f0db32a3f02d3ff68bd0a144e3e7908a7cb63 "$OUT/overlay/app/gpgrt_lock_witness"
printf 'Native link replay exact; no guest run by this script.\n'
