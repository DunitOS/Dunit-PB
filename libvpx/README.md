# libvpx 1.17.0 — native software VP8 and VP9 decoders

The stable upstream [v1.17.0 release](https://chromium.googlesource.com/webm/libvpx/+/refs/tags/v1.17.0)
(2026-08-07) is pinned by archive SHA-256. The official WebM GitHub mirror and
Chromium Git both report peeled release commit
`6df3ec34557879fff673706f4a1d9fbd0f3a6f0e`. The upstream BSD-style `LICENSE`
and separate `PATENTS` grant are both installed. No upstream source patch.

This recipe stages a genuine native x86-64 PIC static `libvpx.a`, public decoder
headers and `vpx.pc`. Upstream's `generic-gnu` C path uses the baseline Dunit
compiler policy without optional architecture assembly, intrinsics or runtime
CPU dispatch. VP8 and VP9 decoders are present, including pthread-backed code;
configure must actually link pthread. Encoder implementations, VP9 high
bitdepth, postprocessing, WebM I/O, tools, examples and upstream unit tests
are excluded from this bounded profile. A container demuxer is a separate
library. No GPU, display, media source, playback, GStreamer or browser claim.

Set `DUNIT_SYSROOT`, `DUNIT_NATIVE_CC` (Dunit OS `tools/dunit-native-cc`),
`LIBVPX_SRC` (exact pinned archive) and isolated `DESTDIR`, then run
`./build.sh`. The native target compiler is used for all compilation and link
checks, with SDK headers and libraries; no host libc headers or libraries.
The stock Dunit compiler driver links its genuine compiler runtime as usual.
Downstream target linkage uses `-lvpx -lpthread -lm`.

## Build and independent host checks

Two fresh runs of this recipe against the native Dunit SDK built from OS
`11dba33a6b84521d70632439bb29e1238e294103`, Dunit-musl
`ecf96b8b191b2ce741bdaa476242c57d4c31b1b2` and GCC 14.2.0 staged
byte-identical trees. The archive is 754,242 bytes, SHA-256
`36521f355688a708e2e6ba09e5a10062480c903fc1293eb372fc52e7980248de`.
The SDK's static `libc.a` SHA-256 is
`eb29b923b8aa88ef19c141c26805a790a09a7e25929e4aa4237f76b35d2fcd53`.
The native witness is a static x86-64 ET_EXEC with no interpreter or dynamic
section; its link map resolves both genuine decoder interfaces from the
staged archive and libc from that SDK. The separate host build of the same
decoder profile passed all four ordinary generated frame tests; this is an
independent check of the fixture and witness, not Dunit guest execution.

## Native witness procedure and observed acceptance

`tests/generate_fixture.py` uses host FFmpeg's VP8/VP9 encoders to make two
IVF clips containing eight 128×96 I420 frames with simple generated bars and
motion. It then uses FFmpeg's independent native VP8 and VP9 decoders (not
libvpx) to make the visible-pixel reference data. No downloaded media.
The witness checks the bounded IVF input, exact geometry, every visible luma
and chroma sample (147,456 samples for each case), each successful decoder
operation, expected frame count, exact EOF and cleanup, at both requested
one- and two-worker configurations. Thread count configuration by itself
is not proof of actual guest thread execution.

```sh
python3 tests/generate_fixture.py "$FIXTURE"
CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" \
    -std=c11 -O2 -Wall -Wextra -Werror -I"$DESTDIR/system/include" \
    tests/native_decode.c "$DESTDIR/system/lib/libvpx.a" -lpthread -lm \
    -Wl,-Map,"$WORK/native-decode.map" -o "$WORK/libvpx_native_decode"
install -d "$OVERLAY/app" "$OVERLAY/tmp/libvpx-fixture"
install -m 755 "$WORK/libvpx_native_decode" "$OVERLAY/app/"
for f in vp8.ivf vp8.yuv vp9.ivf vp9.yuv; do
    install -m 644 "$FIXTURE/$f" "$OVERLAY/tmp/libvpx-fixture/"
done
```

Run the actual native Minimal image with the official Dunit `tools/qemu_test.py`
harness, the supplied overlay and `tests/native-markers.json`. The marker
contract explicitly requires trusted entropy, clean process completion and
VFS cleanup; no compatibility-only entropy.

On 2027-01-01 the actual official harness built a Minimal image from Dunit OS
`4823dfa57f34622b99f161e6bfdd88cf4be26b46` and ran it in QEMU 10.0.13
BIOS/TCG, two vCPUs and 1024 MiB RAM. Verified trusted VirtIO entropy; all
11 required and four forbidden marker checks passed. The native witness
completed with process status 0 and clean VFS handles. All four decoder
cases returned eight frames each with exact visible-pixel matches to the
independent reference: 147,456 samples per case, 1,501 VP8 packet bytes and
862 VP9 packet bytes. Both requested worker configurations passed; the serial
log does not independently establish a worker-thread count.

The originally run ISO's root archive and kernel were extracted afterwards;
all five overlay files, including the exact executable and both fixtures and
references, match their local sources byte-for-byte. The [native receipt](proofs/x86_64.json)
records all artifact and source identities, the full original serial hash
`a78d0412883a98bd49e6bb4f1cf19bbee7d4f778914ace48ca1ba28a2581f283`,
ISO hash `a96e14491fb709173e941acee9abfe3e43a614212258fc89a2271db0fa11e2ff`,
and actual outcomes. Two unsupported `brk` and two `sched_getaffinity`
ENOSYS sentinel diagnostics remain in the serial. No ABI or security-policy
change was made, and none of these diagnostics are hidden.

This qualifies only the generated native decode operations just described;
no broad codec conformance, arbitrary-input or security audit, high bitdepth,
realtime throughput, ARM, container demuxing, media playback, GStreamer or
browser integration claim.
