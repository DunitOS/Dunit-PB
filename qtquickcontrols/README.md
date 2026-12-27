# QtQuick.Controls Basic and QtQuick.Layouts (native Dunit candidate)

Scoped extension of the exact QtDeclarative 6.12.1 interpreter and software QtQuick build. This builds real upstream static QuickLayouts, QuickTemplates2, QuickControls2, QuickControls2Impl, Basic and BasicStyleImpl libraries, plus native-style alias metadata and static import plugins. Other platform/style modules disabled. `QT_QML_NO_CACHEGEN` scopes original resource QML to runtime interpretation (no target JIT, no host runtime substitution). Existing QtBase, QtQml and QtQuick library/resource hashes are preserved; the new build took 302 scoped steps and the old target dry run returned no work. The patch only adds modules and scoped compiler flags, with no rewritten Button/RowLayout sources.

## Reproduction

Build the exact prior QtQuick candidate first. Use its same official QtDeclarative source, toolchain, host-only tools and qualified Dunit runtime. Set CONTROLS_WORK, CANDIDATE_DIR, QT_DECLARATIVE_SRC and CMAKE, then run `build-candidate.sh`. Verify `controls-libs.sha256` and `controls-resources.sha256` from the generated build directory. Use `tests/build-fixture.sh` with exact readback QPA/bridge and DUNIT_OS_ROOT, then `tests/pack-fixture.sh` with prior qualified GUI overlay/base and WM, and `tests/live.py` for QEMU acceptance. No extra capabilities in application descriptor. Only known, generated QML is loaded.

## x86_64 QEMU proof

Actual `import QtQuick.Controls` and `import QtQuick.Layouts`, Basic style. Original two Button items (Run/Reset), exact RowLayout geometry 144x48 at 30,38 and 186,38, actual QQuickWindow mapped at 300,133 360x220. Software scene backend. QMP click (400,195) increments actual QML handler and triggers frameSwapped; background pixels unchanged, badge RGB (39,107,217) -> (49,203,120). Native owned grabWindow images before/after and retained original all exact; independent framebuffer matches, with visible Basic button fill and label glyph colors. Adopted Qt GUI main thread is a real guarded ordinary pthread, stack 2,099,832 bytes, guard 4096; process initial main only joins. QEMU child exit0 and WM reaps client. Exact fixture SHA-256 20cffbd9a3005c3152cdc8f91820923b2080db072e7b5eec77d59a3ad5f03a37.

No claim for full QtQuick.Controls behavior, styles other than Basic, full layout feature parity, GPU, ARM, normal initial-thread startup, accessibility, touchscreen/device input, arbitrary/untrusted QML, or host-style plugin resolution. Serial includes unsupported optional syscall probes; no kernel permission or ABI bypass.
