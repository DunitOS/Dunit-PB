# libjpeg-turbo for DunitOS

The package provides the upstream classic libjpeg API/ABI v6b as `libjpeg.a`
with its public headers for static native x86_64 SDK/musl applications. The
separate TurboJPEG API, Java bindings, image utilities, shared libraries and
optional SIMD are not part of this package. This configuration deliberately
avoids duplicating bundled PNG codec dependencies and makes no acceleration claim.

Use the prepared Dunit native sysroot and compiler wrapper. Example:

```
DUNIT_SYSROOT=/path/dunit-sysroot DUNIT_NATIVE_CC=/path/tools/dunit-native-cc DESTDIR=/path/stage ./build.sh
```

`LIBJPEG_TURBO_SRC` can refer to an already downloaded release archive; the
same publisher-provided SHA256 is checked in either mode. The normal
SDK link uses `-I$DESTDIR/system/include $DESTDIR/system/lib/libjpeg.a -lm`.
Follow upstream notices in LICENSE.md and README.ijg.

Private native test (`tests/build-native-witness.sh`) is not a shipped app.
It generates an odd-sized 47×35 RGB 8-bit image, encodes using the actual
libjpeg memory and file APIs with 4:4:4 sampling and Q95/Q75, then decodes and
checks dimensions, image characteristics, all output bytes and actual
reopened file/stream equivalence. JPEG is lossy: per-channel absolute
error max ≤12/24 at Q95/Q75 respectively, mean ≤2/5, measured across all
4935 bytes against generated input; not exact input recovery. These fixture
limits are not a general image-quality or codec-compliance guarantee.
No external images, hostile corpus, hardware SIMD or ARM qualification.

The package owns `system/lib/pkgconfig/libjpeg.pc` for this static profile. It describes the identical qualified library archive and public headers (see metadata-only update in the proof).
