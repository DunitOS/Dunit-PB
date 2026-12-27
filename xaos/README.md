# XaoS 4.3.2 native Dunit candidate

XaoS is an existing GPL-2.0-or-later fractal zoomer. This candidate compiles
its actual upstream CPU fractal engine and Qt Widgets application, pinned at
commit `85318a73f076443e234e5e41a8354b4441150c61` from
[xaos-project/XaoS](https://github.com/xaos-project/XaoS). The exact Git tree
is `5aa8dfdfacfe85ff0e092fd739e4bf8958c83a28`, and the source tar produced by
`git archive --format=tar` for that commit has SHA-256
`235b01de127ea293a5f8e4609715b9a9499b6cd6ea7be1347a1ee684568a46ea`.
The recipe extracts that exact commit, not mutable checkout files.

## Build

Use `build-candidate.sh` with `CANDIDATE_DIR` pointing to the verified
[QtWidgets candidate](../qtwidgets/README.md), `XAOS_SRC` the pinned Git
checkout, `DUNIT_OS_ROOT` the pinned SDK checkout, `DUNIT_LLVM_BIN` the
qualified LLVM toolchain and `XAOS_LRELEASE` the verified host-only Qt
5.15.15 lrelease executable. A fresh named build subdirectory is required.
The script pins the exact 16 native static Qt/QPA link inputs, host moc,
rcc and lrelease, the source-tree archive and the two source patches. The
build uses C++20 with normal arithmetic (the SDK rejects upstream
`-ffast-math`), upstream long-double CPU and SFFE/GSL options, and normal
QtWidgets; no OpenGL, PrintSupport, Qt Network or host Qt library linkage.
Actual 17 upstream translation catalogs are compiled by the host-only
lrelease and embedded with Qt 6.12.1 rcc. Translated runtime behavior has
not been qualified. The original source includes its own examples, tutorial,
catalogs and icon. The QPA import is the only separate C++ source.

The native unmodified source originally aborted at startup: its experimental
status progress dialog opens before the main window, and the QPA supports
only one native top-level. The Dunit-only two-line patch selects the already
implemented upstream status-in-window-title alternative. It does not fake a
surface or remove required dialogs; actual menu, dialog and fractal behavior
remain intact. The original fail-closed witness is recorded separately in
`proofs/x86_64-unmodified-blocker.json`.

After the first successful zoom, a native close exposed an independent upstream
destructor lifetime error. The original code freed the UI context before
reading the display image pointer through that context. The narrowly scoped
second patch keeps the separately owned display image and palette pointers
while the context is live, clears the canvas reference, tears down the
context and normal timers, and subsequently releases the image and palette.
The original failure is preserved in `proofs/x86_64-original-close-blocker.json`.
No synthetic success, altered exit status, or bypass is used.

Deployment overlay: `/app/xaos`, `/system/share/dunit/apps/xaos/dunit.toml`,
`/system/share/XaoS/{examples,catalogs,tutorial}`, `/assets/icons/xaos.png`,
and `/system/share/licenses/xaos/{COPYING,CREDITS.md}`. The recipe does not
install the program or change the default desktop.

The two fresh builds against the separately built but byte-identical native
QtWidgets libraries produced byte-identical ELF executables. See
`proofs/x86_64-native.json`. Native BIOS/QEMU x86-64 runs verified the original
visible fractal canvas, actual pointer zoom and ordinary red titlebar close.
The final app exited naturally with code 0 and DWM reaped the process; the
canvas crop changed by 314,616 pixels out of 395,200 during the zoom. The native test stages a
separate disposable ISO with the exact prior ScreenCapability desktop kernel
and compositor; run `tests/stage-native.sh` and `tests/run-native.sh` with their
explicit environment inputs. Screenshot comparison verifies the zoom changes
actual content, not merely the cursor or window title.

Unqualified: popup menus/dialogs (current QPA is limited to one native
surface), saving/loading, settings persistence, external URLs, translated UI,
threaded render profiles, full Qt/POSIX compatibility, GPU, ARM and physical
hardware. The guest logs unsupported musl syscall sentinels and a Qt
size-hint warning; no substituted success or relaxed privilege is claimed.
This is a genuine native single-canvas upstream app candidate, not an installed
package or a claim of full application support.

## Separate stable identity and modal candidate

The legacy profile and its limits above remain unchanged. The separate
[modal profile](MODAL.md) qualifies the same real XaoS app against the newer
native modal QPA: Fractal menu action, ordinary zoom, and actual application-
modal About dialog on the pinned Stage5 WM. It is not the default profile.
