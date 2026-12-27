#!/usr/bin/env bash
set -euo pipefail
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ldpath=${DUNIT_LLD:-ld.lld}
archive="$root/target/x86_64-unknown-none/release/libdunit_qpa_private.a"
mkdir -p "$root/out"
functions=(dunit_qpa_init dunit_qpa_connect dunit_qpa_query_screen dunit_qpa_open dunit_qpa_query_size dunit_qpa_next_event dunit_qpa_present dunit_qpa_close)
declare -a roots=() visible=()
for fn in "${functions[@]}"; do roots+=("--undefined=$fn");visible+=("--keep-global-symbol=$fn");done
"$ldpath" -r --gc-sections -T "$root/staticlib.ld" "${roots[@]}" "$archive" -o "$root/out/qpa.o"
objcopy --remove-section=.llvmbc --remove-section=.llvmcmd --strip-debug "${visible[@]}" --strip-unneeded "$root/out/qpa.o"
rm -f "$root/out/libdunit_qpa_private.a"
ar rcsD "$root/out/libdunit_qpa_private.a" "$root/out/qpa.o"
