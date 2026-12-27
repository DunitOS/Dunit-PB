# Native modal and stable Qt identity candidate

Separate static QtWidgets 6.12.1 native x86_64 QPA candidate using
published DunitOS SDK `9d918085ec4a407ab48611904bf700f1ffd8c858` and
Dunit-WM `1b7ffa4c77bb51de44a5d52ec7574c8b132da637`. The
protocol negotiates MULTI and SCREEN as required; RELATED and MODAL are
offered as optional bits. It maps Qt::WindowModal and
Qt::ApplicationModal onto distinct authenticated native roles only
when explicitly negotiated; no modal request is silently downgraded.
Each modal role requires a mapped exact same-session parent. A
nonmodal standalone dialog is an ordinary top-level, not a fake
related role. Dynamic mapped modality or transient-parent changes
hide the exact native surface and require explicit hide/show, because
the native relation and role are immutable for that surface lifetime.

Qt WId is a stable nonzero, process-local opaque platform window
identity allocated before QWindow::create completes. Qt QWidget
records it before show. It is not the compositor surface ID, which is
created by authenticated native CREATE only at mapping time. This
distinction is necessary for real QWidget::nativeParentWidget to
recognize a parent, and avoids breaking widget input semantics.
The private native registry alone owns and dispatches native IDs.
Diagnostic create markers record both ID domains, their parent and
private role to support native receipt checking.
The earlier zero-before-show WId implementation passed narrow QWindow
tests but failed real QDialog(parent) binding and ordinary XaoS zoom.

The exact published Stage5 V3 native proof uses two actual QWidget roots and
real QDialog nested exec loops. Window-modal blocks the owner while
the sibling can receive an ordinary click; application-modal blocks
the sibling too. Actual Cancel returns from each dialog, and the
sibling regains ordinary input. Qt WId and DGUI surface identity
and exact parent/role are checked separately against the real logs.
Both roots exit normally. The production-identical V3 compositor
was independently witnessed before publication. The V3 QMenu regression
uses the exact portable build. The V2 ordinary two-QWindow resize
regression is retained separately; the V3 primary and genuine
application receipts bind exact production compositor bytes.

Scope excludes parentless modal guesswork, arbitrary native window
embedding/Qt foreign handles, runtime mutation of mapped native role,
general modal workflows, IME/composition, clipboard, GL/Vulkan, GPU,
ARM and physical hardware. Optional ENOSYS compatibility fallbacks
remain unchanged. Use separate ordinary QMenu regression and genuine
upstream application receipts; a test fixture is not itself an app port.

## Genuine upstream application checkpoints

* Peg-E: actual Game/New application-modal dialog; a legal board jump
  did not change the exposed parent during modality; actual Cancel
  restored the board, the same move worked afterward, Undo restored
  it, and application exit/reap succeeded. Generic title chrome remains
  an explicit caveat, separate from modal correctness.
* XaoS: actual menu actions, outside dismiss and zoom were recovered by
  stable Qt WId. Actual Help/About modal blocks exposed parent canvas;
  owner close is child-first/advisory, then a reopened dialog's OK
  returns to ordinary fractal zoom and clean close.

These are deliberately narrow real application receipts. The modal
candidate does not propagate native window titles yet: generic title
chrome is possible, including actual Peg-E New Game. No broad Qt claim.

## Build and native regression

`build-candidate.sh` requires the exact published SDK checkout,
verified completed QtWidgets candidate with library manifest and
six measured static resource init objects, qualified LLVM, and new
`MODAL_WORK` output directory outside the Qt build. It builds the
sealed static bridge, Qt platform plugin, actual modal fixture and
QMenu regression fixture without altering the verified Qt build.
Use `tests/stage.sh ELF NEW_ISO_DIR` with the separately qualified
Stage5 disposable desktop test overlay and exact kernel/compositor.
Run `tests/live.py IMAGE NEW_RUN --os SDK_CHECKOUT --firmware QEMU_DATA`
for both modal scopes. `tests/qmenu-regression.py` is the corresponding
ordinary menu scope driver. Source code from older independent
top-level and related QPA candidates remains unchanged.
