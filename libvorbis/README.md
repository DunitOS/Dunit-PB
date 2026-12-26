# libvorbis 1.3.7

Native x86_64 Dunit musl static library recipe, pinned Xiph.Org source release.
Requires the target libogg 1.3.6 package (not host libogg). Its prefix defaults
to the native SDK sysroot or can be explicitly given via `DUNIT_OGG_PREFIX`.
The sole source patch teaches upstream config.sub the Dunit target name; no
codec changes. The compiler option -U__SSE2_MATH__ selects upstream's
existing portable floor-based float-to-int conversion branch because the native
SDK deliberately does not include host GCC intrinsic headers. CPU calling
conventions and x86_64 baseline flags are unchanged.

```sh
DUNIT_SYSROOT=/path/to/dunit-sysroot \
DUNIT_NATIVE_CC=/path/to/DunitOS/tools/dunit-native-cc \
DUNIT_OGG_PREFIX=/path/to/libogg-stage/system \
DESTDIR=/path/to/stage ./build.sh
```

Set `LIBVORBIS_TARBALL` to the exact pinned local archive for offline builds.
Installs libvorbis.a, libvorbisenc.a, libvorbisfile.a, upstream public headers,
pkg-config metadata and license. No binaries are committed.

## Native qualification

On stock DunitOS x86_64 (QEMU BIOS, TCG, 1 CPU, 512 MiB) the actual
statically-linked encoder and decoder used qualified native libogg 1.3.6
to write a one-second mono 48 kHz generated test signal, consisting only of
1 kHz sine and silence. The encoder emitted 64 packets, three Ogg pages and
6040 bytes; decoder returned exactly 48000 samples with clean EOF.
Relative active-signal RMS error was 0.8422% (limit 12%), quiet-region RMS
was zero (limit 0.01 full scale). Actual seek to PCM frame 24000 returned
128 samples from the exact position, with 1.0511% relative error; comment
metadata survived intact. Exit 0 and clean VFS handles. All installed
artifacts and test ELF were byte-identical across independent pinned builds.

See `proofs/x86_64.json` for hashes and measured bounds. The initial SDK
build rejected missing intrinsic headers; the documented portable conversion
branch resolved this without changing codec logic or importing host headers.
No external recordings, music, device playback, adversarial input coverage,
performance claim, full upstream suite or ARM runtime support is asserted.

Upstream checksum: https://github.com/xiph/vorbis/blob/main/releases.sha2
Fixed upstream tag commit: 0657aee69dec8508a0011f47f3b69d7538e9d262.
