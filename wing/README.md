# Wing — planned native browser package

**Not installable yet.** This is a discovery entry, not a build recipe or a
binary package. It does not create `/app/wing`, change the OS or advertise a
usable browser. `python3 tools/pbc.py -s wing` from the Dunit-PB checkout now
returns the upstream pin and `planned-not-installable`. The on-device PBC is a
separate native client: this catalog entry alone does not change it or add a
trusted remote install/fetch route. `tools/resolve_graph.py --target x86_64 wing`
intentionally refuses because no Wing build recipe exists.

## Exact upstream source and actual boundary

- [Wing-Browser at 9cd9e712](https://github.com/DunitOS/Wing-Browser/tree/9cd9e71242f8e938cfe2121e379b48c07b1cdd77),
  package identity `wing` / version `0.1.0`, x86_64, Rust nightly and native Dunit
  SDK; [source archive](https://codeload.github.com/DunitOS/Wing-Browser/tar.gz/9cd9e71242f8e938cfe2121e379b48c07b1cdd77)
  independently retrieved during review (SHA-256 recorded in `source-review.json`).
- [Upstream README](https://github.com/DunitOS/Wing-Browser/blob/9cd9e71242f8e938cfe2121e379b48c07b1cdd77/wing/README.md) explicitly separates legacy bridge and genuine native WPE.
  Ordinary `wing/tools/build.sh` builds only the legacy shell, which needs
  a Linux host-engine service and is not the native browser. Do not package
  that executable as a standalone Wing. The host bridge is untrusted for
  passwords/private data and cannot be a deployment fallback.
- [Selected native visual profile](https://github.com/DunitOS/Wing-Browser/tree/9cd9e71242f8e938cfe2121e379b48c07b1cdd77/wing/engine/native-platform/wpe-selected-graceful-close)
  has actual native CPU-controlled HTML/CSS/JavaScript load/input/reload and
  graceful three-role closure at the frozen DunitOS `4823dfa57f34622b99f161e6bfdd88cf4be26b46`,
  DWM `a1891a155810a71b8cb94b620b862724be0184ec`. The actual public Google page
  rendered but failed strict graceful teardown (Web SIGABRT, UI EIO), so it
  is not a public-site or stable browse claim.
- [Native CPU media profile](https://github.com/DunitOS/Wing-Browser/tree/9cd9e71242f8e938cfe2121e379b48c07b1cdd77/wing/engine/native-platform/wpe-native-cpu-media-handoff)
  records strict local VP8/Opus WebM and muxed MediaSource tests, actual
  UI/Web/Network/Audio waits code0 and CPU rendering. The three historical
  browser executables alone total 502,013,632 bytes; no stock OS deployment,
  current-main complete native build, public YouTube, or arbitrary Internet
  page claim follows from that receipt. The newer IPInt/replacement work is
  separate and not a combined qualified stock package.
- No declared license was found in the pinned Wing top-level or `wing/`
  directory, and `wing/Cargo.toml` lacks `license`/`license-file`. This does
  not mean the source is unlicensed for its owner; redistribution terms are
  unconfirmed for a package. Do not invent an SPDX identifier. WebKit, Rust
  crates, WPE/GStreamer, codecs, fonts, trust-store data and other linked
  dependencies each need their applicable upstream license, notice and
  corresponding-source obligations verified before redistribution.

## Source-first promotion conditions

This entry names a real upstream development pipeline, not a replacement
build script. A future isolated builder must use the exact source, reviewed
patches and SDK/sysroot; the current producer requires additional independently
verified inputs beyond the normal PBC recipe contract. Read the upstream
selected native media and visual README instructions at the pinned commit:

1. Reconstruct WPE WebKit 2.54.5 from the pinned original upstream tarball,
   exact historical `wpe-selected-graceful-close/apply-upstream.py` layer chain,
   then exact `wpe-native-cpu-media-handoff/replay-media.py`; do not overwrite
   older proof pins to make newer source pass. The original source SHA and
   historical native source-tree IDs are in `source-review.json`.
2. Produce an exact compatible native SDK/toolchain, PIC dependency prefix and
   Rust frontend from **current** source with its matching UI/ABI pin, not a
   Linux binary or old object. Upstream `configure-media.sh` requires a fresh
   WPE build root, exact 1,412-file native prefix, native shared runtime, selected
   UI input, exact socket and strong GPG stages, host generators/tools, LLVM
   and a canonical patched WebKit source. These must become a reviewed PBC
   recipe/dependency closure; the ordinary `libwpe`, `glib-core`, `gstreamer-core`,
   `libsoup`, and codec recipes in this repo are prerequisites, not proof that
   their special PIC/role producer is available as ordinary packages.
3. Build real native UI, Web and Network roles and the applicable audio owner;
   verify the complete role graph and executable ELF/ABI. Current selected
   profile uses the DWM-owned launch catalog, PID 1's scoped Web/Network
   supervision, only the Network role's scoped networking, and explicit
   audio/CA/font assets. `fixtures/staging/stage-media.py` is a private image
   assembler intentionally requiring exact owner and frozen base artefacts;
   it is not an ordinary install script. Do not replace `/app/init`, DWM,
   netd, boot policies, service/privilege configuration, or trust assets via
   an application package. An approved compatible stock OS launch profile
   and exact independent tests are prerequisites; no broader privileges.
4. Provide package-size, bounded download/extraction, disk space and atomic
   generation/rollback handling for the complete real closure. Verify precise
   file ownership and licensing. Keep generated binaries and archives out of
   Git. Only qualified optional prebuilt artifacts may use separate release
   assets; no deployment route or publisher trust is implied by this entry.
5. Run native controlled page/input/reload/close and media qualification on
   the actual supported stock target, then separately qualify actual public
   HTTPS, Google and YouTube using genuine network/capture and strict role exits.
   Do not substitute the host bridge, weakened tests, synthetic public pages,
   or successful compilation for a native install. Confirm legitimate launch
   from the installed PBC transaction and clean removal/rollback.

At that point remove `planned.toml` and add a real source-first `package.toml`,
`build.sh`, exact artifacts/dependencies and qualification receipts. No
coexistence of planned and build manifests is allowed. Until then no fake
build-success stub or browser package is provided.
