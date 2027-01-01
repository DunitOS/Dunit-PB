#!/usr/bin/env bash
# Cross-bootstrap only the C wrapper, never the two C++ witness units.
set -euo pipefail
: "${DUNIT_LLVM_BIN:?pinned host LLVM 23.1.5 bin}"
: "${DUNIT_SYSROOT:?matched strict Dunit SDK sysroot}"
: "${DUNIT_BUILTINS:?matched target builtins archive}"
: "${OUTPUT:?absolute fresh output directory}"
HERE=$(cd -- "$(dirname -- "$0")" && pwd)
B="$DUNIT_LLVM_BIN"; S="$DUNIT_SYSROOT"; RT="$DUNIT_BUILTINS"
mkdir -p "$OUTPUT"
test ! -e "$OUTPUT/guest.o" && test ! -e "$OUTPUT/clang-cxx-exception-guest"
"$B/clang" --no-default-config --target=x86_64-unknown-dunit --sysroot="$S" -nostdinc \
  -isystem "$S/include" -isystem "$B/../lib/clang/23/include" -D__DUNIT__=1 \
  -fno-stack-protector -fno-pic -ffunction-sections -fdata-sections -O2 -Wall -Wextra -Werror \
  -c "$HERE/clang-cxx-exception-guest.c" -o "$OUTPUT/guest.o"
"$B/clang" --no-default-config --target=x86_64-unknown-linux-musl --ld-path="$B/ld.lld" \
  --sysroot="$S" -nostdlib -static -Wl,-z,separate-loadable-segments,-z,noexecstack,-z,relro,-z,now,--gc-sections,--no-undefined \
  "$S/lib/crt1.o" "$S/lib/crti.o" "$OUTPUT/guest.o" -o "$OUTPUT/clang-cxx-exception-guest" \
  -Wl,--start-group "$RT" "$S/lib/libc.a" -Wl,--end-group "$S/lib/crtn.o"
