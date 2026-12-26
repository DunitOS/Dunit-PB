# giflib for DunitOS

Upstream giflib6.1.3, native x86_64 static `libgif.a` and public `gif_lib.h`.
The official source archive SHA256 is checked. Only the upstream library
build target is used, no utilities/shared libraries or external image codecs.

```
DUNIT_SYSROOT=/path/dunit-sysroot DUNIT_NATIVE_CC=/path/tools/dunit-native-cc DESTDIR=/path/stage ./build.sh
```

Optionally set `GIFLIB_SRC` to the downloaded official source archive. Link
with `-I$DESTDIR/system/include $DESTDIR/system/lib/libgif.a -lm`. Preserve
upstream license and copyright notices.

Private native test generates a benign 41x27 8-color GIF89 still image:
normal and interlaced LZW encode/decode, exact every palette index and RGB
value, transparency index 5 and delay/disposal control metadata. Both memory
callbacks and actual guest file paths are tested, including exact compressed
file vs memory bytes and exact decoded output. No external images or malformed
corpus, animation playback, ARM, GUI or physical hardware claim.
