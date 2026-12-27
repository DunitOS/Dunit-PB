#!/bin/sh
# Private freestanding AArch64 one-shot witness, not a musl package build.
set -eu
[ "$#" -eq 2 ] || { echo "usage: $0 PINNED_SOURCE_ARCHIVE OUTPUT_DIR" >&2; exit 2; }
src=$(realpath "$1")
out=$(realpath -m "$2")
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
cc=${AARCH64_CC:-aarch64-linux-gnu-gcc}
ar=${AARCH64_AR:-aarch64-linux-gnu-ar}
hostcc=${HOST_CC:-cc}
case "$("$cc" -dumpmachine)" in aarch64*) ;; *) echo "not an AArch64 compiler" >&2; exit 2;; esac
printf '%s  %s\n' ed9fa05b338a5b308eca0c25e93fe4ba8e3adfaa6f94bedf1f39b0a0d1010751 "$src" | sha256sum -c -
[ ! -e "$out" ] || { echo "choose a fresh output directory" >&2; exit 2; }
mkdir -p "$out"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT HUP INT TERM
tar -xzf "$src" --strip-components=1 -C "$tmp"
# GCC internal limits.h has complete compiler-defined C limits. Suppress its
# hosted system-header include chain because this private test has no libc.
flags="-O2 -ffreestanding -fno-stack-protector -fno-pie -fno-asynchronous-unwind-tables -fno-unwind-tables -ffunction-sections -fdata-sections -DXXH_NO_STREAM -DXXH_NO_XXH3 -DXXH_NO_STDLIB -DXXH_memcpy=__builtin_memcpy -DXXH_memset=__builtin_memset -DXXH_memcmp=__builtin_memcmp -D_LIBC_LIMITS_H_"
inc=$("$cc" -print-file-name=include)
"$cc" $flags -nostdinc -isystem "$inc" -I"$tmp" -c "$tmp/xxhash.c" -o "$out/xxhash.o"
"$cc" $flags -nostdinc -isystem "$inc" -I"$tmp" -c "$here/main.c" -o "$out/main.o"
"$ar" rcs "$out/libxxhash.a" "$out/xxhash.o"
"$cc" -nostdlib -static -no-pie -Wl,--build-id=none,-z,max-page-size=4096,--gc-sections,-T,"$here/layout.ld" -o "$out/xxhash_arm.elf" "$out/main.o" "$out/libxxhash.a"
"$hostcc" -O2 -DXXH_NO_STREAM -DXXH_NO_XXH3 -I"$tmp" "$here/oracle.c" "$tmp/xxhash.c" -o "$out/oracle"
python3 - "$out/data.bin" <<'PY'
from pathlib import Path
import sys
Path(sys.argv[1]).write_bytes(bytes((i*73+19+(i>>4))&255 for i in range(3072)))
PY
"$out/oracle" < "$out/data.bin" > "$out/expected.txt"
