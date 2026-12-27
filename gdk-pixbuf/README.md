# GdkPixbuf 2.44.8 (native experimental static profile)

Build the real upstream library and its **built-in PNG and JPEG** loaders
with the native Dunit x86-64 musl SDK. The archive has 15 target ELF object
members. GLib, GObject, GIO, libffi-call, PCRE2, libpng, zlib and libjpeg-turbo
are the previously qualified exact target dependencies. There is no host
image-library fallback. The `libpng` and `libjpeg-turbo` packages own their
corresponding `.pc` records. Source bytes match GNOME's published digest; no
signature claim is made.

Use the canonical recipe with `DUNIT_SYSROOT`, `DUNIT_NATIVE_CC`,
`DUNIT_PIXBUF_DEPS` (merged verified `system/` package stages),
`DUNIT_GLIB_MKENUMS`, `DUNIT_GLIB_GENMARSHAL` (exact GLib 2.90.3 native host
Python generators), and `DESTDIR`. Pass `GDK_PIXBUF_SRC` to use a local pinned
release archive. Meson uses `system='dunit'`, static library, upstream core
and the two actual codecs. No target executables are run on the build host.

The Dunit-only build-layer patch excludes dynamic loader discovery, tools,
translations and benchmark executables; unsupported formats are not enabled.
The second narrow Dunit-only patch uses 8192-byte internal I/O chunks rather
than upstream's 65536-byte on-stack buffers. The initial native run found an
actual stack guard fault in `load_from_stream` with the original 64 KiB stack
buffer. No kernel behavior, limits, page protections or decoder error checks
were changed. The read loops already process short chunks until EOF; the
larger 26,136-byte fixture exercises multiple reads.

`fixtures/generate.py` uses Python zlib and Pillow only on the host to generate
original small RGBA geometry and a grayscale gradient JPEG, plus a larger
RGBA texture. They are not dependencies of the built library and are not
shipped as installed images. `fixtures/native_witness.c` loads real files from
Dunit MemFS, checks all pixels, nearest-neighbor and flip, PNG roundtrip,
incremental and GIO stream loading, JPEG lossy tolerance, and a real missing
file error. `fixtures/check_native.py` verifies saved QEMU JSON/serial receipts
with the actual child status, not merely harness success. The two clean
native builds (archives, installed headers, pkg-config and test executable)
were byte-identical; both BIOS QEMU runs passed on the same known Green Tea
kernel.

## Boundaries

Only trusted/generated local PNG and JPEG and the listed ordinary operations
on x86-64 are qualified. No Glycin sandbox, dynamically loaded modules,
other codecs, global MIME database, arbitrary/untrusted image support,
security guarantee, ARM64, physical hardware, GPU or complete GTK/GDK
window-system backend is claimed. Runtime uses real GLib/GIO, and the existing
musl brk fallback remains visible in serial. The tests do not alter any kernel
policy or ABI. The original source is LGPL-2.1-or-later; its notice is installed.
