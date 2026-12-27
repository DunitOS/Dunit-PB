# Fontconfig 2.19.0 — explicit local font selection

Official release dated 2026-12-27; the source archive matches the publisher's
SHA-256 manifest. Detached publisher signature not independently checked.
Meson 1.11.0, native Dunit compiler and isolated target pkg-config build
against pinned qualified FreeType, zlib and Expat. No host dependency fallback.
Two clean builds produced identical archive, headers and pkg-config data.

Native QEMU BIOS x86_64, two CPUs, no NIC, exact strict candidate kernel
with trusted CPU entropy ready. An explicit trusted generated XML rule
substitutes a family alias, FreeType queries the original geometric test font,
its charset contains O and A but not Z, and a single explicit in-memory font
set resolves the correct family and file path. Exit0 and clean VFS.
The first test used global default substitution and logged a missing system
default config; the final witness uses the supplied config and no default
configuration. Unsupported brk/readlink diagnostics are retained.

Only the library, headers and pkg-config metadata are staged. System-wide
configuration, symlink trees, on-disk font cache, scanning font directories,
tools and untrusted XML/fonts are not qualified; the underlying Expat recipe
is experimental. No GTK/Pango/display/GPU/ARM or broad conformance claim.
The original generated font fixture is produced by freetype/tests/generate-font.py.
