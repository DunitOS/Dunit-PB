# Cairo 1.18.6 — native CPU image surfaces and FreeType glyphs

Official 2026-09-20 release, SHA-256 verified against the publisher release
announcement, detached signature not independently checked. LGPL/MPL
license files retained.

Static x86_64 native Dunit musl build with exact qualified Pixman 0.46.4,
FreeType 2.15.0 and zlib 1.4 dependencies in one staging tree. Meson cross
mode, native Dunit compiler, isolated target pkg-config and no wrap
fallback. Fontconfig, PNG, zlib-dependent Cairo output surfaces, GLib and
platform display backends are disabled. FreeType's external zlib remains
enabled as its dependency. Both clean recipe builds were byte-identical.
Compiler warnings from upstream are retained in the build logs; this is
an experimental profile for trusted generated data, not a security claim.

Three actual native QEMU BIOS x86_64 commands, two CPUs, no NIC, all Exit0
with clean VFS. Cairo image surface compares 418 pixels, clipped OVER and
translated fill. Cairo-FT loads original deterministic geometric test font
(from the FreeType recipe's generate-font.py) and compares all 576 pixels of
an unhinted O glyph against its outline, exact 128 opaque pixels. The
existing standalone FreeType/zlib witness independently checks glyphs
at 16/32 ppem and byte-exact font compression. All three applications
linked using the staged pkg-config data, no host library fallback.
Existing brk fallback diagnostics retained. Prior Pixman-only receipt is
historical. No general font parsing, display/GPU, Fontconfig/Pango, GTK
itself, ARM or broad conformance claim.
