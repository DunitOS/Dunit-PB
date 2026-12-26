# libogg 1.3.6

Official latest release (2025-06-16) from Xiph:
https://downloads.xiph.org/releases/ogg/libogg-1.3.6.tar.gz
Its verified SHA256 matches the source checksum published by the upstream
release: `83e6704730683d004d20e21b8f7f55dcb3383cdf84c0daedf30bde175f774638`.
Official release tag peeled commit
`be05b13e98b048f0b5a0f5fa8ce514d56db5f822`. License BSD-3-Clause.
The checksum and source are retained; no independent signature verification
claim is made.

Supply `DUNIT_SYSROOT`, `DUNIT_NATIVE_CC`, `DESTDIR`, optionally
`LIBOGG_TARBALL` (cached exact official archive) and `JOBS`.
The recipe checks the published archive hash and cross-builds the native
static container library with CRC checks enabled. The only patch registers
the Dunit target triplet in the shipped config.sub; library sources are
unchanged. Installs libogg.a, the public/generated Ogg headers, pkg-config
metadata and upstream license beneath `/system`. No codec, music/audio
data, player, or command is installed.

Actual native Dunit x86_64 QEMU qualification uses three **synthetic
non-media byte packets** of lengths 13, 1024 and 3072. Real bitpack 13-bit
values roundtrip, encode/flush three pages to a guest file, read in
137-byte chunks through ogg_sync/pagein, compare all 4109 payload bytes,
page/packet sequence, stream serial, BOS/EOS, granules 0/1024/4096, total
file size 4209, and clean EOF. The initial fixture incorrectly expected a
nonzero first-header granule; upstream framing.c canonically sets it to
zero. That actual failed fixture is preserved; only the test input and
expectation were corrected. The library bytes are unchanged and reproduced
on a fresh build. No external media or protected recordings, adversarial
corpus, codec, playback, full suite, or ARM runtime claim.
