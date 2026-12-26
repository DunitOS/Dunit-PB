# GNU gawk 5.4.2

Native x86_64 Dunit musl static local-data profile. Signed official release.
Upstream's sandbox mode is always enabled for this port, restricting
script-level redirections/command execution. Native dynamic extensions,
persistent allocation, MPFR, network input, recursive source includes and
file-producing diagnostic modes are unavailable. Explicit argv regular-file
input and stdin are intended; unsupported metadata keys are not fabricated.
This is a minimal local data processor, not a general untrusted-code
containment guarantee. ## Native qualification

Actual x86_64 DunitOS (QEMU BIOS TCG, 1 CPU, 512 MiB) fixture created
local regular CSV data and trusted literal AWK programs. Native GNU awk
matched all expected stdout bytes: five records / three fields; associative
map totals apples 7/2, bananas 8/2, pears 3/1, total sum 18; ordinary regex
filter matched two rows; inherited stdin and explicit local -f script
were exact. Unavailable process/group identity PROCINFO fields were absent,
not reported as invented numeric IDs. Missing-file, directory, unsupported
local output redirection and unsupported profiling all refused (Exit 2),
no destination files were created and original CSV and primary script bytes
were preserved. Ten real native children (six successes, four expected
refusals), parent Exit 0, VFS handles clean.

The observed first run exposed unsupported console stat metadata: descriptor
existence is now checked with actual F_GETFD, while file input still requires
true regular-file fstat. Longer fixture scripts use ordinary -f rather than
altering the native 128-byte argv limit. Directory input now propagates
EISDIR instead of upstream warning-and-success. The official GNU release
detached signature verified against official GNU keyring
D1967C63788713177D861ED7DF597815937EC0D2. Installed CLI and license matched
byte-for-byte across two fresh pinned builds; see `proofs/x86_64.json`.

No system(), pipes, network connections, dynamic loading or untrusted scripts
were exercised. Upstream restricted-mode behavior is not offered as a general
containment guarantee; unsupported modes are not qualified merely because
their unused symbols link into the executable. No console-stdin, ARM, hostile
corpus, performance or full upstream-suite qualification.

```sh
DUNIT_SYSROOT=/path/to/dunit-sysroot \
DUNIT_NATIVE_CC=/path/to/DunitOS/tools/dunit-native-cc \
DESTDIR=/path/to/stage ./build.sh
```
Specify GAWK_TARBALL for the exact local pinned source archive.
