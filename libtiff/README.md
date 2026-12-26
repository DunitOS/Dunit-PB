# libtiff for DunitOS

Native static LibTIFF4.7.2 C profile for x86_64 Dunit SDK/musl. This deliberately
narrow build enables upstream uncompressed and Deflate TIFF using the exact
prior native-qualified external zlib1.4 archive and development headers.
Other optional codecs, C++ API, utilities, shared libs and external image
libraries are disabled. Upstream x86_64 predictor uses baseline SSE2;
the matching compiler intrinsic resource directory is explicitly selected
without host libc headers or optional ISA flags. Upstream license notice included.

```
DUNIT_SYSROOT=/path/dunit-sysroot DUNIT_NATIVE_CC=/path/tools/dunit-native-cc \
DUNIT_ZLIB_PREFIX=/path/zlib-stage/system DESTDIR=/path/stage ./build.sh
```

Optional `LIBTIFF_SRC` points to the pinned official release archive. The
build checks both source and exact target zlib bytes. Link with
`-I$DESTDIR/system/include -I$DUNIT_ZLIB_PREFIX/include
$DESTDIR/system/lib/libtiff.a $DUNIT_ZLIB_PREFIX/lib/libz.a -lm`.

The private native witness writes generated 37x23 RGB and RGBA 8-bit TIFF
files, uncompressed and zlib Deflate with horizontal predictor, five-row
strips including final partial strip, exact ordinary tags and unassociated
alpha. It reopens each actual guest file twice without mmap for exact
scanline and strip byte comparisons and checks all declared metadata values.
No external images, hostile/malformed corpus, ARM, other TIFF codecs, GUI or
full format compliance/security claim.
