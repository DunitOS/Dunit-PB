# Isolated native two-top-level QPA candidate

This is a static QtGui 6.12.1 native x86_64 Dunit QPA candidate, separate
from the qualified single-top-level recipe. It uses DunitOS SDK
`efcb146091e4aee051cdca2c148c2a90a3a18ba8` with mandatory negotiated
MULTI and SCREEN features, XRGB surfaces, one process inbox owner,
and independently acknowledged surface/raster state (maximum four).
The private C ABI is not a public system or Qt ABI; only its eight
multi-session functions are exported. No X11 or Wayland backend is used.

`build-candidate.sh` takes a verified completed QtGui candidate with its
artifact manifest, a clean pinned SDK checkout, the pinned LLVM tools
and a distinct new output directory. It does not edit the existing Qt
source/build or the older single-top-level recipe.

The ordinary native fixture creates two real Qt QWindow/QBackingStore
windows with separate visible raster content. `tests/live.py` drives
real QEMU user input and records a receipt only if both receive scoped
focus, pointer and key/text, one is independently resized and re-painted,
one closes while the other remains live and repaints, then both close
with a clean process exit. The test overlay app ID is
`multi_surface_witness`.

Intentionally unsupported: related child windows, popup, tooltip,
modality/transient parents, IME/composition, clipboard, GL/Vulkan,
hardware GPU, ARM, multi-monitor, and general Qt applications. This
candidate does not install Qt or advertise a fully qualified package.
The [Peg-E relink witness](proofs/x86_64-peg-e.json) records an actual
upstream QtWidgets application with these exact plugin/bridge archives:
a real game move, pixel-exact Undo and normal close on Stage4 DWM.
Normal menus and dialogs are not yet qualified. Continuous resize races,
hide/show/reopen, advisory close refusal, creation refusal visibility and
modifier reset on focus loss also remain unqualified for this candidate;
do not infer them from the two-window test.

Use `tests/stage.sh` with the separately qualified Stage3 desktop
test overlay and kernel; it verifies the exact compositor/kernel
hashes and creates an isolated bootable test image. Follow with
`tests/live.py IMAGE NEW_RUN_DIR --os SDK_CHECKOUT --firmware QEMU_DATA`.
The original single-window candidate's optional ENOSYS compatibility
fallbacks are not removed by this plugin. A functional checkpoint is
not a claim that every optional libc call is implemented.
