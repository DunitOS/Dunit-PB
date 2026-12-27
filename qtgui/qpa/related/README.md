# Native related Qt QPA candidate

Separate, opt-in static QtWidgets 6.12.1 x86_64 QPA candidate using the
published DunitOS SDK `4b6924a931de68aa70dfdf3aea0b607005b75429`.
Dunit-WM Stage4 default compositor (commit
`968c4fc5ab0334c08eefb100352c63e302f352aa`) provides scoped related
roles, measured placement and popup outside dismissal.

The C bridge still requires negotiated MULTI and SCREEN features.
The related bit is optional; ordinary top-level windows remain viable
when the bit is absent. Popup/dialog creation requires a mapped
`QWindow::transientParent()` in the same authenticated process session;
global Qt placement is converted into a bounded parent-local hint.
The platform defers a parentless popup creation by at most one GUI
turn when Qt has not yet finished publishing the relation, then refuses
without inventing a parent. No focus-based parent guessing is used.
The immutable native ID is associated with its exact parent ID and
retained children are destroyed child-first. A native retired subtree
is reconciled locally rather than issuing stale destroy calls.
An intermediate focus leave does not manufacture Qt application
deactivation when it is immediately replaced by another native focus
target; true blur clears cached modifiers and publishes inactive state.

## Native tested scope

A real QtWidgets `QPushButton::setMenu()` opened a real `QMenu` with
a native ID distinct from its parent, with visible screen pixels and
exact parent-local anchor. A real `QAction` triggered once and caused
a visible parent repaint; reopening created a fresh popup ID.
An outside click dismissed it without triggering another action;
the parent retained its repaint and then exited normally. A native
two-independent-QWindow regression passed on this candidate as well.
Portable rebuild of the same QtWidget artifacts, exact SDK source
archive, plugin, sealed bridge and linked fixture was byte-identical.
Five bridge host tests and ELF validation passed.

Programmatic parentless menus that do not supply a Qt transient parent
were observed to be refused; this is intentional scope, not support
for arbitrary popup parent inference. The Qt warnings about arbitrary
raise/keyboard grab remain; popup interaction in this narrow tested
path is handled by the compositor. Nonmodal transient support is
exposed but Qt dialog interaction is not claimed without its own native
witness. No modal dialog loop, IME/composition, clipboard, GL/Vulkan,
hardware GPU, ARM, multi-monitor, or complete Qt application claim.
Legacy single and independent top-level candidates remain unchanged.
Optional ENOSYS compatibility fallbacks remain unchanged.

A [separate genuine Peg-E 1.3.7 checkpoint](proofs/x86_64-peg-e-menu.json)
shows the upstream Game menu visibly rendered, and selecting New reaches
its actual modal QDialog. The present candidate explicitly refuses modal
windows; no dialog or clean application recovery was observed in that
run. The menu observation is a partial result, not a fully qualified
Peg-E related port. Parent-not-yet-mapped immediate child creation,
standalone parentless dialogs, arbitrary repeated/nested menus, keyboard
menu navigation, tooltips, and hide/reopen of non-menu windows remain
unqualified.

## Reproduction

`build-candidate.sh` expects a completed verified QtWidgets candidate,
clean pinned DunitOS SDK checkout, qualified LLVM, and new
`RELATED_WORK` output directory outside the Qt build. It verifies
all library and resource object hashes before linking.
`tests/stage.sh ELF NEW_ISO_DIR` replaces only the ordinary test app
binary in a separately qualified Stage4 disposable desktop test
overlay and verifies kernel and compositor hashes.
`tests/live.py IMAGE NEW_RUN_DIR --os SDK_CHECKOUT --firmware QEMU_DATA`
drives actual QEMU user input and only records PASS after visible
popup/action/dismissal/parent behavior and clean exit.
