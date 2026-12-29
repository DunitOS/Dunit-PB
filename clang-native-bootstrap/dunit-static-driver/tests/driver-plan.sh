#!/usr/bin/env bash
# Run only against a built/patched Clang paired with real adjacent ld.lld.
# This test verifies a job plan, not actual compilation or native execution.
set -euo pipefail
: "${CLANG_BIN:?absolute path to patched compiler}"
: "${DUNIT_SYSROOT:?absolute prepared target SDK path}"
: "${TEST_ROOT:?empty test directory}"
[[ "$CLANG_BIN" == /* && "$DUNIT_SYSROOT" == /* && "$TEST_ROOT" == /* ]]
test -x "$CLANG_BIN"
test -x "$(dirname "$CLANG_BIN")/ld.lld"
for f in crt1.o crti.o crtn.o libc.a libc++.a libc++abi.a libunwind.a libclang_rt.builtins-x86_64.a; do
  test -f "$DUNIT_SYSROOT/lib/$f"
done
test -d "$DUNIT_SYSROOT/include/c++/v1"
mkdir -p "$TEST_ROOT"
test -z "$(ls -A "$TEST_ROOT")"
cat > "$TEST_ROOT/probe.cpp" <<'SRC'
#include <span>
#include <cstdio>
int main() { int data[]={41,42}; std::span<int> s(data); std::printf("%d\n",s[1]); return 0; }
SRC
run() {
  "$CLANG_BIN" --driver-mode=g++ --no-default-config --target=x86_64-unknown-dunit --sysroot="$DUNIT_SYSROOT" "$@"
}
run -std=c++20 -### "$TEST_ROOT/probe.cpp" -o "$TEST_ROOT/probe" > "$TEST_ROOT/plan.txt" 2>&1
python3 - "$TEST_ROOT/plan.txt" "$DUNIT_SYSROOT" "$(dirname "$CLANG_BIN")/ld.lld" <<'PY'
from pathlib import Path
import shlex,sys
text=Path(sys.argv[1]).read_text()
sysroot,lld=sys.argv[2:]
jobs=[shlex.split(line) for line in text.splitlines() if line.startswith(' "')]
cc=next(job for job in jobs if '-cc1' in job)
ld=next(job for job in jobs if job[0]==lld)
assert cc[cc.index('-triple')+1]=='x86_64-unknown-dunit'
assert '-D__DUNIT__=1' in cc or '__DUNIT__=1' in cc
assert cc.index(sysroot+'/include/c++/v1') < cc.index(sysroot+'/include')
for a in ['-static','--no-dynamic-linker','--no-undefined','noexecstack','separate-loadable-segments','--mmap-output-file']:
 assert a in ld, a
for a in ['crt1.o','crti.o','libc++.a','libc++abi.a','libunwind.a','libclang_rt.builtins-x86_64.a','libc.a','crtn.o']:
 assert sysroot+'/lib/'+a in ld,a
assert '/usr/bin/g++' not in text and 'x86_64-unknown-linux-musl' not in text
print('DUNIT_STATIC_DRIVER_PLAN_PASS')
PY
for flag in -shared -pie -static-pie -Wl,-z,execstack -fuse-ld=bfd; do
  if run -### "$TEST_ROOT/probe.cpp" "$flag" > "$TEST_ROOT/negative-${flag#-}.txt" 2>&1; then
    echo "expected rejection: $flag" >&2; exit 1
  fi
done
if "$CLANG_BIN" --no-default-config --target=x86_64-unknown-dunit -### "$TEST_ROOT/probe.cpp" > "$TEST_ROOT/negative-sysroot.txt" 2>&1; then
  echo "expected explicit sysroot rejection" >&2; exit 1
fi
echo 'DUNIT_STATIC_DRIVER_NEGATIVE_PASS'
