# PCRE2 10.50

Official maintained release, 2026-12-14 (released 2026-12-15), exact archive:
https://github.com/PCRE2Project/pcre2/releases/download/pcre2-10.50/pcre2-10.50.tar.gz
SHA256 `6b82c13aec938cc8187e31d067277160ebd2262524c3ecd2dbf392511d623e4d`.
The actual detached signature was valid against the project-published
primary OpenPGP fingerprint `A95536204A3BB489715231282A98E77EB6F24CA8`,
signing subkey `BACF71F10404D5761C09D392021DE40BFB63B406`.
Official tag peeled commit: `0553d50c83f3862d5100518110f83ff7f7fe3e49`.
The upstream signed archive, original signature and license are retained
in the separate native evidence. Licence is BSD-3-Clause WITH PCRE2-exception.

This package builds the static 8-bit interpreter with Unicode and the
POSIX wrapper, with JIT, JIT executable-memory support, and 16-/32-bit
libraries disabled. It does not install pcre2grep, pcre2test or any CLI.
No new kernel, executable-memory, process authority or permission behavior
is introduced.

Set `DUNIT_SYSROOT`, `DUNIT_NATIVE_CC`, `DESTDIR`, optionally
`PCRE2_TARBALL` (cached exact official archive) and `JOBS`.
The recipe checks the archive hash, uses an explicit non-Linux Dunit cross
target, and installs libpcre2-8.a, libpcre2-posix.a, public headers and
pkg-config metadata beneath `/system`, together with the upstream licence.

Real native x86_64 QEMU qualification uses a small simple bounded text
fixture: version 10.50, Unicode available, JIT unavailable;
ASCII named captures and exact offsets; ordinary case-insensitive match
and NOMATCH; six UTF-8 Cyrillic letters matched by Unicode property with
byte offsets 4:16; POSIX wrapper captures and ordinary NOMATCH. Direct
PCRE2 matching uses explicit match/depth/heap limits (1000/64/128 KiB).
The POSIX wrapper uses tiny ordinary text and a simple pattern.
This is not a full upstream test suite, broad regex performance/security
claim, JIT, 16-/32-bit, CLI, or ARM runtime qualification.
