# FLAC 1.5.0 — native lossless technical PCM qualification

Official 2025-02-11 source release pinned to Xiph's published SHA-256.
Native Dunit musl static libFLAC only; deliberately scalar baseline ISA,
single-threaded, without Ogg, CLI or C++ dependencies. The Xiph
BSD-3-Clause license is retained.

## Qualified x86_64 paths

- Bounded in-memory encode/decode of generated non-musical technical PCM
  (fixed-frequency test sine, silence, signed PCM ramps/extrema and
  deterministic pseudo-random samples).
- Native 16-bit stereo at 48 kHz: 65,537 frames, 131,074 samples,
  262,148 PCM bytes; 119,026-byte FLAC stream, 17 blocks.
- Native 24-bit mono at 44.1 kHz: 32,771 frames, 98,313 PCM bytes;
  42,881-byte FLAC stream, nine blocks.
- Actual upstream encoder verification enabled, bounded seek/tell memory
  callbacks and finalized STREAMINFO parsed directly for exact
  channel/sample-rate/bit-depth/sample count and MD5 from an independent
  host PCM-byte oracle. Separate native decoder checks **every** sample,
  reported metadata, exact block/sample counts, MD5, end-of-stream and
  clean finish. Both actual native runs exit 0 with identical encoded
  sizes and checksums; no playback, audio file or device I/O.
- Real API rejects requesting multiple encoder threads in this
  single-threaded build, and reports no Ogg support.

No audio playback or music generation, file persistence, Ogg FLAC,
CLI, other sample depths/channel/rate combinations, optimized/parallel
codec, other architectures, security/hostile input or whole upstream
suite claim. See [x86_64 receipt](proofs/x86_64.json). Generated test
witness is private and not installed by build.sh.

Upstream: [release](https://xiph.org/flac/2025/02/11/flac-1-5-0-released.html)
and [download checksum](https://xiph.org/downloads/).
