# XaoS 4.3.2 — native stable identity and modal profile

This is a **separate native candidate**, not a change to the legacy single-canvas
recipe in [README.md](README.md). It builds the same upstream source and same two
reviewed patches. It does not replace the ordinary XaoS port or the desktop
defaults. The exact 52 application objects match the existing legacy proof;
only the QPA platform and sealed bridge are different link inputs.

## Exact build inputs

- DunitOS `9d918085ec4a407ab48611904bf700f1ffd8c858` and Dunit-WM
  `1b7ffa4c77bb51de44a5d52ec7574c8b132da637`.
- The verified QtWidgets 6.12.1 candidate and LLVM 23.1.5, plus the same
  host-only moc, rcc, lrelease 5.15.15, official XaoS Git revision/tree/archive,
  canonical static archives, resource initializers and source patches as legacy.
- Build the [modal QPA](../qtgui/qpa/modal/README.md) with its own
  `build-candidate.sh` against the pinned public SDK. The native static
  platform archive and private sealed bridge must be the exact tested bytes:
  `8a3048a6461d148ea29b4d32fcde18ac00017a7bb0c8c873e040ff7134f6eee7`,
  `755afe71e8f212dcf8a8a119dd70cd81d21df63e5f6b8aaa64a81b3d3ac8a92d`.
  The separately rebuilt modal platform from the final public SDK produced
  those identical archive hashes.

Run `build-modal-candidate.sh` with the legacy environment inputs
(`CANDIDATE_DIR`, `XAOS_SRC`, `DUNIT_OS_ROOT`, `DUNIT_LLVM_BIN`, `XAOS_LRELEASE`) and:

```sh
export XAOS_MODAL_QPA=/absolute/modal-build/libqdunit_modal.a
export XAOS_MODAL_BRIDGE=/absolute/modal-build/bridge/out/libdunit_qpa_private.a
export XAOS_BUILD_NAME=xaos-modal-candidate
./build-modal-candidate.sh
```

The script requires a fresh build directory. It verifies all 14 unchanged Qt
library/resource inputs and both replacement QPA archives, all 52 app object
hashes against the existing native proof, the SDK ELF checker, and the final
native ELF SHA-256 `d3b1d427b37b674d79ac6545e35366bbc6b23ea331bfd8a898a12d48a8bc37b6`
(29,419,152 bytes). A second source compilation with the final public SDK
checkout produced the exact same ELF and object set. Original app patches and
install overlay layout are unchanged; no host Qt or host libc linkage is used.

## Native test scope and limitations

The earlier related QPA delivered actual XaoS menu events but did not change
canvas pixels during an ordinary zoom: only 54 pixels changed. The negative
result remains recorded separately in `proofs/x86_64-related-zoom-regression.json`.
A diagnostic-only app trace confirmed both original child and parent Qt mouse
press/release handlers received button state. The corrected modal QPA gives
Qt a stable, nonzero process-local WId distinct from the authenticated native
surface identifier. The original source was **not changed** to work around the
regression. On the Stage4 related fallback, the real Fractal menu toggled the
upstream Fast julia mode action (visible checkbox and app status), outside
click dismissed the menu, and ordinary zoom worked: 314,680/395,200 pixels changed
in the same session and 314,691/395,200 in the separate ordinary session.
Both exited naturally with code 0 and DWM reaped the process.

On the exact Stage5 production-identical V3 compositor
`d52368e8ce6a5d1b1bc5abb73244b61b6f8aa1b94fa4ee77c5d744067cec2190`, the official
XaoS Help → About route rendered its actual upstream `QMessageBox::about` as
an application-modal child with a distinct native ID. Real pointer hold on the
exposed parent did not change either measured parent canvas crop; the modal
remained visible. Parent titlebar close intentionally routes the advisory
close to the active modal first, leaving the parent alive. Reopening allocated
a fresh modal, clicking the actual OK button dismissed it, another ordinary
zoom changed 314,505/395,200 pixels, and ordinary parent close exited code 0
and was reaped. The V2 production-identical compositor repeated the test with
314,506 changed pixels. No guest fault or panic was observed.

To reproduce, use `tests/stage-modal-native.sh BUILD_DIR NEW_STAGE_DIR` with the
pinned native kernel fixture/boot tree and previous Peg-E desktop overlay,
`DUNIT_NATIVE_BASE` (qualified fixture build containing userspace and Limine),
`DUNIT_FIXTURE_OVERLAY`, `DUNIT_FIXTURE_ISO_TREE`, and `DUNIT_MODAL_WM` pointing
to the exact V3 compositor ELF. The staging script reconstructs the byte-identical tested root archive from the disposable overlay,
replaces the witness application and WM, and uses the exact test-only desktop
config. It does not install or persist anything on the host. Then run:

```sh
python3 tests/run-modal-native.py NEW_STAGE_DIR/test.iso NEW_RUN_DIR \
    --os "$DUNIT_OS_ROOT" --firmware "$DUNIT_QEMU_DATA"
```

The script drives only actual QEMU left-button and relative-pointer events, with
no guest network. It takes real framebuffers, checks distinct role-4 child IDs,
visible modal mapping, blocked parent canvas pixels, modal dismissal, post-modal
zoom, close and native exit/reap. The exact action sequence lives in
`tests/modal-actions.json`. Historical receipts record both V2 and V3, and
`proofs/x86_64-modal-script-native.json` records an additional successful
execution of the source test script (same exact V3 tested ISO). Screenshot
hashes are retained; generated screenshots, binaries and ISO archives are not
committed here. Visual proof is a scoped witness, not a general Qt guarantee.

This qualification covers the tested x86_64 CPU raster QEMU interactions only.
Not qualified: all dialogs/window hierarchies, file chooser, saving/loading,
settings persistence, arbitrary nested menus, keyboard grabs/navigation, GPU,
ARM, multi-monitor, or hardware boot. Qt still reports unsupported size hints,
raise and keyboard grab in some paths, and its About title decoration displays
`Window`. Known unsupported syscall sentinels occur. No privilege relaxation,
synthetic screenshot, invented modal parent, or substituted exit is used.
