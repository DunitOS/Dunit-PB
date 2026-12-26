# sbase (selected native x86_64 CLI subset)

Official MIT-licensed [sbase](https://git.suckless.org/sbase/) commit
`52f075d1fbaea818ae220cf90f800cde38d7fe44` is fetched and built as normal
Dunit musl-static native x86_64 executables. No Linux executables or
kernel changes are required. The source-only recipe installs only
`cat`, `head`, `tail`, `wc`, `grep`, and `basename` in `/app`; upstream
LICENSE is installed alongside the package.

`build.sh` requires a prepared Dunit musl native SDK, OS-owned baseline
compiler wrapper, and isolated `DESTDIR`. A supplied `SBASE_SRC` Git
checkout is optional; the recipe archives the exact pinned commit into
a fresh build directory. Two independent builds were byte-identical.

The `proofs/x86_64.json` lists actual QEMU native normal and negative
command behavior: concatenation, line range, byte/word/line counts,
UTF-8 character count, regex line numbers, suffix removal, missing file,
and absent match. Six binaries, nine cases. Dunit musl's documented
`brk` ENOSYS sentinel causes allocator mmap fallback and diagnostic
messages for some stdio commands; it did not break tested behavior.
This is not the full upstream test suite, broad POSIX parity, or ARM
runtime qualification. ARM64 native session remains unqualified.
