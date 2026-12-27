# Pixman 0.46.4 — native software compositing

Static native x86_64 Dunit musl build of the official upstream source.
The archive matches the publisher's SHA-512 manifest and recipe SHA-256;
a detached signature was not independently verified. Meson cross mode
uses the Dunit compiler wrapper and empty target pkg-config search.
MMX/SSE2/SSSE3 optional fast paths and GNU inline assembly are disabled;
upstream C paths remain available, with compiler TLS and pthread support.

Two clean builds (one manual and one actual recipe) with consistent
source directory basename produced identical static archive, public headers
and pkg-config data. The basename matters because upstream diagnostics retain
relative source paths. An initial build using a different basename produced
different diagnostic path bytes and was not treated as identical.

Native QEMU BIOS x86_64, two CPUs, no NIC: an independently linked fixture
compared 117 pixels after clipped premultiplied-alpha OVER and another 117
after SRC, plus the exact region intersection. It exited 0 with clean VFS.
The existing unimplemented brk diagnostic is retained in the serial evidence.
This qualifies the generated CPU memory-surface operations only: no display
backend, accelerated renderer, full Pixman conformance, GPU or ARM claim.
