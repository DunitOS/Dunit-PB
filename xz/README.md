# XZ Utils / liblzma 5.8.5

Maintained upstream release 2026-12-03, exact source archive downloaded from
the official project release:
https://github.com/tukaani-project/xz/releases/download/v5.8.5/xz-5.8.5.tar.xz
SHA256 `753b33d20371fc0765e202763ef7771000b255fcb0b73951cf8c2baa86be47d2`.
The actual detached signature was valid against the public key published by
the upstream maintainer, fingerprint `3690C240CE51B4670D30AD1C38EE757D69184620`.
The official tag's peeled commit is
`4ff438ec456af147cd881dc2e168c7d555ef5b51`.
Upstream core library and CLI are 0BSD; individual build helpers and some
other upstream components have separate licenses. All supplied license
texts are retained. The GNU getopt replacement was not needed in this build.

Supply the actual Dunit-native `DUNIT_SYSROOT`, `DUNIT_NATIVE_CC`, `DESTDIR`,
optionally `XZ_TARBALL` (cached exact official archive) and `JOBS`.
The build verifies the pinned archive hash, uses static single-thread C
code, disables optional CPU-specific assembly/carryless CRC, omits scripts
and extra executables, and leaves upstream sandbox detection automatic
(no supported secondary platform sandbox was detected). This does not
change Dunit's existing capability or kernel enforcement.

Installs `/app/xz`, `/system/lib/liblzma.a`, public liblzma headers in
`/system/include`, and upstream licenses in `/system/share/licenses/xz`.

**Native CLI scope: stdout-only named input, read-only tests.**
Default named-output behavior is deliberately rejected rather than
pretending Dunit has POSIX inode identity, mode/ownership metadata or safe
source retirement. This includes named-output operations with `--force`
or `--keep`. Use `xz -c INPUT` or `xz -dc INPUT.xz` with an actual stdout
destination (the tested native SDK fixture duplicates an owned exclusive
file into child stdout). The normal stdin-to-stdout path and read-only
`-t` / list paths remain upstream; only tested operations are qualified.
No permission/metadata gate is bypassed and source files remain intact.

Real x86_64 QEMU qualification: liblzma compressed and decoded a 65,536-byte
binary fixture through memory and actual guest file I/O, byte-for-byte;
the actual xz CLI compressed to an owned stdout file, tested the stream,
decoded to another owned stdout file, and compared every byte. Source
preservation, named-output rejection, library→CLI integrity check,
host-produced ordinary text decoding, and truncated-stream errors were
also observed. Native musl's unsupported optional resource/advisory probes
fall back normally; no real sysinfo/getrlimit/uid/fadvise support is asserted.
No ARM runtime, multithread, named-output, metadata, or full upstream suite
claim. See the exact native receipt.
