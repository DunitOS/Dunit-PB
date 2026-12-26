# FFmpeg 9.1 — minimal experimental native ffprobe profile

Official signed 9.1 release, archive SHA256 pinned by the build. GPG signature
verified with the official published release key (fingerprint
FCF9 86EA 15E6 E293 A564 4F10 B432 2F04 D676 58D8). LGPL-2.1-or-later
profile, no GPL/nonfree optional components. This does not establish blanket
redistribution compliance; retain exact source and configure settings.

This is strictly a local, single-thread WAV/PCM metadata probe with a static
Dunit musl SDK build. Not `ffmpeg`, `ffplay`, network, hardware, a universal
media engine, or general multithreaded library support. Two clean independent builds of the normalized-source-path recipe produce
byte-identical staged artifacts. The exact final native x86_64 executable
reports PCM s16le, 8000 Hz, two channels, duration 1.000000 for the generated
WAV fixture and exits 0 with clean VFS handles. An independently linked
libavformat/libavcodec witness using the same feature profile before debug
path normalization decodes all 8000 stereo frames (32000 bytes) exactly and
exits 0. Both run in ordinary QEMU BIOS on the same local test image.
The musl allocator logs unsupported brk but successfully uses its normal
fallback; no fake syscall or metadata support. The test decoder source and
fixture generator are included; do not infer general codec or ARM support.
