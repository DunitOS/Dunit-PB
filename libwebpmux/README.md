# libwebpmux 1.6.0

The four original upstream WebP mux sources (`anim_encode`, `muxedit`,
`muxinternal`, `muxread`) built into a native x86-64 Dunit static archive.
This package supplies the `WebP::mux` dependency required by WebKit's default
Skia image-encoder option. It preserves the existing still-image and demux
packages; `libwebpdemux` supplies their shared `mux_types.h` header and the
matching `libwebp.pc`/`libsharpyuv.pc` metadata.

Set `DUNIT_SYSROOT`, `DUNIT_NATIVE_CC` and `DESTDIR` and execute `build.sh` as
with the existing WebP packages. `LIBWEBP_SRC` can point to the exact official
source archive for offline builds; its SHA-256 is checked. The package builds
static objects with no host library substitution and installs upstream license,
header and pkg-config template.

Two independent builds were byte-identical. The native QEMU test at 256 MiB
uses only locally generated opaque pixel data. It encodes a lossless still,
sets and reads back XMP metadata, compares decoded pixels byte-for-byte, then
assembles two lossless WebP frames through the real mux API and verifies the
native demux animation metadata, timestamps and all 280 RGBA bytes. Both
markers pass, the application exits zero and VFS handles are clean. The
observed compatibility-only entropy and unsupported legacy musl probe are
recorded. This does not claim full WebKit, GPU, a browser page, broad codec
qualification, a CLI, hostile input fuzzing or ARM support.
