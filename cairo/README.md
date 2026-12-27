# Cairo 1.18.6 — native CPU image-surface profile

Official 2026-09-20 release, SHA-256 verified against the publisher's
release announcement. Detached signature not independently checked.
The upstream LGPL/MPL license files are retained.

Static x86_64 native Dunit musl build with exact qualified Pixman
0.46.4 archive and headers. Meson uses cross mode, native Dunit compiler,
a single target pkg-config directory and disabled wrap fallback. Fontconfig,
FreeType, PNG, zlib, GLib and platform display/output backends are disabled.
This is the ordinary CPU raster stage for future native GTK, not yet
a GTK-ready full Cairo profile.

Native x86_64 QEMU BIOS, two CPUs, no NIC: independently linked test compared
209 memory pixels after clipped premultiplied-alpha OVER and another 209
after translated rectangular fill, and tested an allocated image surface.
All 418 pixels matched the integer oracle, process Exit 0 and clean VFS.
Native unsupported brk fallback diagnostics remain in the serial receipt.
Two clean builds including the actual recipe yielded identical library,
public headers and pkg-config data. No display, font, acceleration, ARM or
general Cairo conformance claim.
