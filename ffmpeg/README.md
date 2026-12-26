# FFmpeg 9.1 — minimal experimental native threaded WAV/PCM profile

Official signed 9.1 release, archive SHA256 pinned by the build. GPG signature
verified with the official published release key (fingerprint
FCF9 86EA 15E6 E293 A564 4F10 B432 2F04 D676 58D8). LGPL-2.1-or-later
profile, no GPL/nonfree optional components. This does not establish blanket
redistribution compliance; retain exact source and configure settings.

Current profile builds actual static native ffmpeg and ffprobe with pthreads.
The C-only SDK lacks stdatomic.h; the recipe hash-checks and copies only a
genuine GCC 14 compiler resource header into a private work directory,
never host libc headers or a fabricated atomic implementation. Native atomic
witness on four emulated CPUs joined two 1000-increment threads with exact
result 2000. Both normalized independent builds of the explicit threaded
profile have byte-identical executables and config files with the same SDK
and compiler paths.

In isolated x86_64 QEMU BIOS with no NIC, ffprobe reports pcm_s16le at 8000 Hz,
two channels, duration 1.000000. Actual ffmpeg decodes the original generated
one-second deterministic technical PCM WAV, writes s16le data, starts and
joins five native threads, and exits 0. An independent native C verifier reads
the output and checks every sample, all 8000 stereo frames (32000 bytes) and
exact EOF, then exits 0. All three native processes report clean VFS handles.

Unsupported syscall diagnostics (brk, getrusage, prctl, sched_getaffinity) remain in the serial receipt; no fake syscall
success or ABI, security policy or metadata changes. Only this local WAV/PCM
profile is qualified, not full codec coverage, ffplay, network, hardware
video/audio device integration, arbitrary input, security or ARM. FFmpeg
libraries are not separately staged as a general multithreaded SDK. Earlier
single-thread ffprobe proof is historical, not proof for current binaries.
