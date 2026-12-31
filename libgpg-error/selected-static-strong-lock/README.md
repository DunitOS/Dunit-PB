# Explicit selected native static libgpg-error 1.62: strong POSIX locks

This is an independently qualified **optional** selected static-role producer.
The existing `libgpg-error/build.sh`, package manifest, historical selected
prefix and previously qualified shared/PIC workflow remain untouched. This
profile is not installed or selected by default. On an independent checkout of
Dunit-PB, the actual recipe checker reported the same 69 recipes and zero
errors before and after applying these additive files; reversing them restored
the exact original recipe tree.

## Why a separate static configuration is required

The genuine original selected-prefix libgpg-error 1.62 archive
`e2d3e146ca0dbdaf707b913796ed784c8b9bf12bde52452065c7549fdb4cf4c4`
was built using a native wrapper whose links are static, but upstream configure
never saw a **literal** `-static` in `LDFLAGS`. Upstream `m4/threadlib.m4`'s
`gl_WEAK_SYMBOLS` cross-probe guessed ELF weak references available; the actual
`src/posix-lock.c` then tests weak `pthread_cancel` presence as its pthread
availability heuristic (it does not cancel threads). When that weak reference
remains undefined in a static final image, libgpg-error's normal lock APIs may
skip actual native mutex operations while returning success. The unchanged
Dunit strict static ELF checker rejected this weak undefined symbol in the
first real selected WPE role link.

Do **not** disable thread support, add a fake cancellation API, accept undefined
weak symbols, or change the prior shared/PIC stage. The upstream configure
macro explicitly disables imported weak-symbol detection for a real
`LDFLAGS=-static` link. The separate producer uses that supported upstream
configuration with the pinned real source, actual current native Dunit libc,
actual Clang/LLD and PIC compilation. Genuine POSIX mutex operations are
therefore strongly referenced. No cancellation functionality is supplied or
claimed: the existing native `pthread_cancel` contract remains ENOTSUP.

## Actual corrected producer

- Official upstream libgpg-error 1.62 archive SHA
  `d83366a8b18ed79fcd8225bf5711bf7091edde40728b6a490b8ad0a7c012efd7`.
- Same native Dunit triplet recognition fixes already in the existing recipe,
  native current strict SDK libc SHA `eb29b923b8aa88ef19c141c26805a790a09a7e25929e4aa4237f76b35d2fcd53`,
  exact target compiler wrapper and builtins pins checked. Actual configure
  `CFLAGS='-g -O2 -fPIC' LDFLAGS=-static`; no invented cached weak-probe result.
- Actual fresh configure: `weak ... no`, POSIX threads selected,
  `pthread_mutex_t` size 40. Generated config `USE_POSIX_THREADS=1`,
  `USE_POSIX_THREADS_WEAK` undefined. Generated native target lock object ABI
  remains 40 bytes. Both real `gpg-error.h`/`gpgrt.h` generated headers and
  `gpg-error.pc` byte-identical to previous selected prefix; actual defined
  global symbol set identical (415 names, none added/removed).
- Corrected actual archive SHA
  `33200ffdecd7ea356cc702695b46d878c70ab7c6ebd6eec3ded3752c07dc48c8`,
  actual `posix-lock.o` strong undefined native `pthread_mutex_init/lock/trylock/`
  `unlock/destroy` references, no `pthread_cancel` reference, no undefined weak
  symbols in the archive and zero `R_X86_64_32/32S` relocations. Two clean actual
  native producer builds made byte-identical archives, headers and pkg-config;
  `expected-stage.sha256` captures the exact separate output.

## Actual native lock qualification

The independent genuine `gpgrt-lock-witness.c` tests native direct mutex
init/lock/busy/unlock/destroy and two actual pthread workers contending on one
real gpgrt lock; neither the witness nor the corrected final link forces
`pthread_cancel` or uses a synthetic mutex. The old archive/no-force native
link negative is correctly rejected by the unchanged ELF checker; the
old actual provider-force comparison is metadata only, not the chosen
profile and not guest-run. The corrected genuine archive links without it,
actual strict ELF checker and unchanged kernel PHDR oracle PASS, and the
actual linked gpgrt branches call native pthread mutex functions directly.

Corrected reproducible native ET_EXEC (262160 bytes) SHA
`99a0dd1c71561bc97b7e2c789f9f0db32a3f02d3ff68bd0a144e3e7908a7cb63`
was verified as exact bytes inside the developer ISO. Official DunitOS
Minimal SDK terminal QEMU harness exit 0; actual worker TIDs 3 and 4 under
PID 2, both ready, exited 0 and joined; actual busy code 32787,
blocked-until-release, shared sentinel `25252525`, guest app exit 0 and clean
VFS handles, no forbidden hits. Entropy is compatibility-only; no crypto or
TLS qualification. See `witness/` for the exact source, native link replay,
actual marker manifest, raw guest serial and receipt, and host comparator
proof. Raw host-only scratch paths and trailing display whitespace in text
receipts are normalized for tracking; original raw hashes and source proof
archive hash are retained in `proof.json`. The exact raw guest serial bytes
are retained losslessly as `witness/guest/qemu-serial.full.log.b64` (decode with
`base64 -d` and verify the receipt SHA); the adjacent `.log` view trims only
trailing display whitespace for source tracking.

## Reproduction (separate output only)

Use the existing pinned current native SDK and the actual upstream source
archive, with the original package's native target compiler wrapper (exact
hash verified). The literal `-static` configure mode is upstream's actual
feature test, not a fabricated cached answer.

```sh
bash build-selected-strong-gpg-error.sh "$SDK_ROOT" "$GPG_ERROR_SOURCE_ARCHIVE" \
    ../source/target-cc "$SDK_ROOT/gpg-error-selected-strong-lock-candidate"
(cd "$SDK_ROOT/gpg-error-selected-strong-lock-candidate/stage" \
    && sha256sum -c /absolute/path/to/expected-stage.sha256)
```

Run the independent exact source-only witness replay from scratch within the
native SDK root; the replay uses the corrected producer's fixed separate stage
and never changes the historical selected prefix:

```sh
cp -a witness "$SDK_ROOT/gpg-lock-source-replay"
bash "$SDK_ROOT/gpg-lock-source-replay/replay-corrected.sh" \
    "$DUNITOS_ROOT" "$SDK_ROOT/fresh-gpg-lock-witness-replay"
```

Then use the actual official QEMU developer-overlay harness command in
`witness/guest/command.txt`, with the freshly produced witness overlay and
marker manifest (the command receipt has host path prefixes normalized).
The build and link replay commands do not execute a target binary on the host.

**Selected WPE handoff:** use only the separately pinned corrected archive in
the explicit selected static role link list (one provider), retain the existing
qualified prefix for other workflows. Verify final linked ELF and native
runtime separately. This package-level lock proof does not qualify libgcrypt
crypto, WPE/WebKit, browser process launch, pages, HTTPS, or media.
