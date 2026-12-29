# Native libwebpdemux 1.6.0

The existing `libwebp` still-image recipe remains unchanged. This source-only companion package compiles exactly the original two upstream demux library sources (`anim_decode.c`, `demux.c`) with the genuine Dunit SDK compiler wrapper, using the same pinned upstream 1.6.0 release as `libwebp`. It provides a static library and separate public demux headers; the already available decoder, encoder, and SharpYUV library are dependencies. It also supplies the upstream pkg-config templates for all three companion archives because the existing still-image package does not install its `.pc` files.

```
DUNIT_SYSROOT=/path/dunit-sysroot DUNIT_NATIVE_CC=/path/tools/dunit-native-cc DESTDIR=/path/stage ./build.sh
```

`LIBWEBP_SRC` optionally points to the exact official pinned source archive. Link order for a static consumer is `libwebpdemux.a libwebp.a libsharpyuv.a -lm`. The new archive does not enable any optional SIMD/threading, and does not provide libwebpmux or encoding utilities. Full arbitrary WebP input, ARM64, shared linking, GPU decoding and WebKit runtime are unqualified.

The native witness creates two opaque 8×6 lossless frames in memory via native upstream libwebp, assembles one standard animated RIFF container, and checks still-image demux, two frames' exact duration/metadata, forward/backward iteration, decoded fragment pixels, exact RGBA canvases and timestamps, and animation reset. The witness is a local generated ordinary sample, not a fuzz or hostile corpus.

Native QEMU passed with clean exit 0 and VFS handles. Both original still-image archive hashes are byte-identical to their existing PB proof. Two clean demux builds produced the identical native 22634-byte archive SHA256 `3aa86a9c64bf8167c60b474f8636a8f6dc26edf92c1e41f9f5d128649eed0a4f`. Relative source filenames keep upstream assertion diagnostics reproducible without leaking build directories. The guest witness is a 415576-byte ELF SHA256 `25059a8b9811bd87f64b2a6c84079b0b5437142a93bc861d052e71646d8d341b`.
