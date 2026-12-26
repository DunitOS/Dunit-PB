# Zstandard / libzstd 1.6.0 — native DunitOS

Pinned official zstd 1.6.0 published 2026-11-23/24; release asset SHA-256 `2ba599ae2a257976278e7e71e998433a387bfd18aa7b78678229fd5d84f5e9b8` verified against both the official GitHub release digest and published separate SHA-256 file. BSD-3-Clause license selected. The license notice is retained and installed.

## Build and installation

Required `DUNIT_SYSROOT`, `DUNIT_NATIVE_CC`, `DESTDIR`; optional `ZSTD_SOURCE_ARCHIVE` caches the identical official tarball. The build always verifies the digest. Single-thread static x86_64 native Dunit musl CLI (`zstd`, `unzstd`, `zstdcat`) and `/system/lib/libzstd.a`; headers `zstd.h`, `zstd_errors.h`, `zdict.h` and pkg-config metadata installed `/system/include` and `/system/lib/pkgconfig`. No host library or root installation is used. Upstream portable scalar C/XXHash path, no specialized SIMD intrinsics/assembly/BMI2, no thread pool, legacy dictionary/frame decoder, optional gzip/xz/lz4 dependencies or sparse allocation by default. Ordinary modern zstd frames are interoperable.

## Native CLI scope — stdout-only, read-only tests

Dunit does not implement the complete POSIX file metadata, stable inode and named-file retirement contract. Named output, CLI dictionary-training output and explicit source removal are rejected before creating/replacing/deleting a file, including with `--force`/`--keep`. A second guard at the file-opening boundary prevents accidental entry into a named-output path. No metadata/security-sensitive check was bypassed, and no POSIX metadata preservation is claimed. Use `zstd -c INPUT` or `unzstd -c INPUT.zst` with an actually owned/redirected stdout destination; the qualified SDK fixture creates an exclusive output and duplicates it into child stdout through existing SpawnArgs. The upstream stdout path, read-only `-t`, and static libzstd APIs remain unchanged. Named CLI `zstdcat` decodes to stdout. No `zstdmt` alias is installed. Other options not covered by the native evidence, including training CLI, multithreading, metadata, recursive and benchmark features, are not qualified.

## Actual native qualification

The exact final x86_64 QEMU BIOS/TCG image ran actual native `zstd --version`, the CLI owner fixture (existing SDK descriptors plus SpawnArgs Dup), and an independent linked libzstd consumer; all three outer commands exit 0 with clean VFS handles. Five genuine child CLI operations succeed and four ordinary unsupported named-output/`--rm` requests exit 1 before output creation or source removal. Native `zstd -c --check` compresses 1,048,613 bytes across multiple blocks to 524,411 bytes. The CLI integrity check, native `unzstd -c`, host zstd 1.5.7 frame decoding (524,495 bytes), `zstdcat` text interoperability, and native `libzstd` independent decode/roundtrip compare all data byte-for-byte. The static library also accepts workers=0 and correctly rejects workers=1. Original source and compressed frame remain intact. No unsupported metadata syscalls occur in the final guarded path. Existing native musl brk ENOSYS diagnostics are the known allocator fallback, not metadata success.

Evidence is in `proofs/x86_64.json` and the separate native proof pack. No kernel changes, ABI, file permission or network authority changes, ARM hardware support, benchmark performance or whole upstream test-suite claim.
