#!/usr/bin/env bash
set -euo pipefail
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ldpath=${DUNIT_LLD:-ld.lld}
archive="$root/target/x86_64-unknown-none/release/libdunit_qpa_private.a"
mkdir -p "$root/out"
functions=(dunit_qpa_multi_init dunit_qpa_multi_connect dunit_qpa_multi_open dunit_qpa_multi_query_size dunit_qpa_multi_next_event dunit_qpa_multi_present dunit_qpa_multi_destroy dunit_qpa_multi_disconnect dunit_qpa_multi_connect_related dunit_qpa_multi_open_related dunit_qpa_multi_connect_modal dunit_qpa_multi_set_title dunit_qpa_multi_connect_clipboard dunit_qpa_multi_clipboard_set dunit_qpa_multi_clipboard_get)
declare -a roots=() visible=()
for fn in "${functions[@]}"; do roots+=("--undefined=$fn");visible+=("--keep-global-symbol=$fn");done
"$ldpath" -r --gc-sections -T "$root/staticlib.ld" "${roots[@]}" "$archive" -o "$root/out/qpa.o"
objcopy --remove-section=.llvmbc --remove-section=.llvmcmd --strip-debug "${visible[@]}" --strip-unneeded "$root/out/qpa.o"
rm -f "$root/out/libdunit_qpa_private.a"
ar rcsD "$root/out/libdunit_qpa_private.a" "$root/out/qpa.o"
