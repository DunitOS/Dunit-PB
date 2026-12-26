# FFmpeg 9.1 — experimental native threaded WAV/PCM and FLAC

Official signed 9.1 release, archive SHA256 pinned by the build. GPG signature
verified with the official published release key (fingerprint
FCF9 86EA 15E6 E293 A564 4F10 B432 2F04 D676 58D8). LGPL-2.1-or-later
profile, no GPL/nonfree optional components. Retain the exact source and
configure settings; this is not blanket redistribution compliance.

The recipe builds actual static native ffmpeg and ffprobe with pthreads.
The C-only SDK lacks stdatomic.h; the recipe hash-checks and copies only a
genuine GCC 14 compiler resource header into a private work directory,
never host libc headers or a fabricated atomic implementation. Two independent
clean builds and the staged recipe have identical executables; the independent
configuration headers also match the staged configuration.

Eight commands ran in isolated native x86_64 QEMU BIOS, four CPUs, no NIC,
with strict trusted CPU entropy ready. Generated one-second 8000 Hz stereo
PCM WAV was probed, decoded to raw PCM, encoded to FLAC, and decoded from
FLAC back to raw PCM. The independent C PCM verifier checks every sample
(8000 stereo frames, 32000 bytes) and exact EOF on both raw outputs.
A separately qualified libFLAC decoder, used only by the independent test
fixture, checks all FLAC samples, STREAMINFO, MD5, and EOF. Three actual
ffmpeg invocations created and joined five native threads each. All eight
processes exited 0 with clean VFS handles. ffprobe independently reports
pcm_s16le and flac metadata. The earlier WAV-only and single-thread receipts
are historical.

Unsupported brk, getrusage, prctl and sched_getaffinity diagnostics remain.
No fake syscall success or ABI/rights change. Only trusted generated local
WAV/PCM and FLAC are qualified; no arbitrary input, general codec coverage,
playback, network, ARM, device integration or security guarantee. Libraries
are not staged as a general multithreaded SDK.
