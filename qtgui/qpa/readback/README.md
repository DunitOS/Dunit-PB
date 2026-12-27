# Opt-in owned raster backing-store snapshot

This profile is a one-method derivative of the independently pinned scoped clipboard QPA variant. It changes no protocol, native surface, permission, clipboard, or lifecycle operation. `QPlatformBackingStore::toImage()` returns `image_.copy()`, a deep copy of that exact backing-store instance's raster QImage (format, extent and metadata retained). Empty/unallocated images stay empty. There is no global display capture, other-surface readback or host authority. The additional raster allocation has the same existing bounded dimensions (up to 4096×4096); allocation failure yields a null QImage per Qt. The original raster remains valid independently.

Build `qtgui/qpa/clipboard` from the exact published SDK OS d570521eab28c8109678738f56878054e30bb439 with the qualified QtWidgets build. Set `CANDIDATE_DIR`, `DUNIT_LLVM_BIN`, `CLIPBOARD_BRIDGE` (exact existing sealed archive), `READBACK_WORK` (new distinct directory), then run `build-candidate.sh`. It verifies input source/artifacts and output archive. The clipboard archive and default profile remain untouched. Link the new archive *instead of* any other QPA variant, using the unchanged clipboard bridge.

Actual static QtQuick native software-rendered fixture: `QQuickWindow::grabWindow()` exact 320×240 initial and post-real-click pixel samples; retained initial QImage remains pixel exact after update. Independent QEMU framebuffer samples agree. Public WM c7a787762472ce8dcdf7e498dbc8509ca1b083ad (exact de358716d30ca636146c7b1a169192433266ba19f0f6bbffaaab88b8abbffaeb), native x86 guest worker join and GUI exit0/reap. This is window backing-store raster readback only, not hardware GPU or screen capture, arbitrary QtQuick, ARM or physical hardware support.

The derived QPA also passed the ordinary two-process UTF-8 clipboard regression
with a fresh empty paste after source exit and clean reaping of both processes.
See [regression receipt](proofs/x86_64-clipboard-regression.json).

[Physical input witness](input-witness/README.md) qualifies native wheel
direction, Shift selection, Ctrl shortcut and actual right-click menu action.
No QPA change is required for these observed operations.
