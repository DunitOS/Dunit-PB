# libwebp for DunitOS

This package provides upstream libwebp still-image encoder/decoder and its
actual static SharpYUV dependency for native x86_64 SDK/musl applications.
Optional SIMD and threading are disabled. Utilities, mux/demux/animation,
external image readers and shared libraries are not packaged. No hardware
acceleration or complete WebP specification coverage claim.

```
DUNIT_SYSROOT=/path/dunit-sysroot DUNIT_NATIVE_CC=/path/tools/dunit-native-cc DESTDIR=/path/stage ./build.sh
```

Use the prepared Dunit SDK sysroot and native compiler wrapper. Optionally
set `LIBWEBP_SRC` to the official downloaded release archive; the same pinned
SHA-256 is validated in either case. The compiler link should use
`-I$DESTDIR/system/include $DESTDIR/system/lib/libwebp.a $DESTDIR/system/lib/libsharpyuv.a -lm`.
Follow upstream COPYING, PATENTS and AUTHORS notices.

The private native witness creates 53x39 generated 8-bit RGB and RGBA pixels
in padded rows. Upstream lossless exact encoding (including invisible RGB
under fully transparent alpha) is followed by actual allocated and caller-
provided strided destination decode. It verifies all dimensions, bitstream
features, each channel byte and untouched input/output padding. No external
images or malformed corpus; this is a native x86_64 QEMU qualification, not an
ARM runtime claim or generalized decoder validation.
