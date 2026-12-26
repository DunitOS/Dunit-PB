# libarchive 3.8.12 — native in-memory archive library

Official upstream security/bugfix release (2026-12-22). Source archive
pinned SHA-256 matches the published official GitHub release asset digest.
Minimal config.sub patch identifies the actual Dunit cross target, using
the prepared native musl wrapper and only the exact byte-verified target
zlib 1.4 archive and headers. Other optional external compression,
cryptography, XML and iconv integrations, xattr/ACL and command-line
programs are not included in the qualified build. The mixed upstream
BSD/CC0 notice is retained as COPYING and 175 original source/header
leading notices. No host archive library is staged.

## Native qualification

Actual x86_64 QEMU BIOS in-memory ustar and gzip+ustar for three known
ordinary regular-file entries, including an empty file, ASCII text and
131,073 bytes of deterministic binary payload. Verification includes
independent bounded ustar header/checksum/mode/UID/GID/mtime/size/padding
checks, exact file bytes and both zero end blocks, plus independent decoding
of the gzip stream using the previously qualified native zlib and exact
byte comparison against the raw tar. Actual libarchive read paths also
return the same ordered names/metadata/data, intended filter and archive
EOF. Guest exits zero and VFS handles are clean. Static native library
objects, exact archive/ISO readback and repeat build evidence are verified.

This qualifies an ordinary finite in-memory library path only. Archive
metadata is serialized and read back, **not applied to a filesystem**.
No extraction, persistent storage, preservation of file ownership/ACLs,
hostile-input security, other archive formats/compression filters,
bsdtar/bzip tools, ARM or whole upstream suite claim is made. The test
uses explicit none/gzip filters and never invokes an external program.
See [x86_64 receipt](proofs/x86_64.json). Test fixture is not installed.

Upstream: [official release](https://github.com/libarchive/libarchive/releases/tag/v3.8.12)
and [download page](https://www.libarchive.org/).
