# Native scoped window-title QPA follow-up

Separate static QtGui 6.12.1 native x86_64 QPA candidate on the
stable-WId modal profile. The SDK is the published DunitOS
`9d918085ec4a407ab48611904bf700f1ffd8c858` (it already provides
`MultiWindowConnection::set_title`). Published Dunit-WM `497616921c5f00e937d5b082e8cfab0154ae10da`
provides actual visible chrome updates, integrated by DunitOS
`e67be02270214a561257acc76e6bdbd4564be46b`. The build remains
pinned to the tested unchanged SDK9d commit above.

The private C entry `dunit_qpa_multi_set_title` takes the exact live
surface ID and bounded immutable valid UTF-8 bytes (0–160), rejecting
embedded NUL and invalid UTF-8 before any request. The QPA reads the
initial Qt window title after accepted native create and before exposing
the window; subsequent QWindow title changes use the same scoped
operation. It bounds conversion and truncates UTF-8 only at a code
point boundary. Title state is not process-global, not a Qt WId, and
not a permission or application identity. Native compositor strips
display control/bidi overrides, keeps titles attached to the accepted
surface lifecycle, and updates damage for title-only changes.
Registry/dock identity remains the application manifest.
No raw application titles are added to diagnostic logs.

Before the compositor binding, valid scoped SetTitle acknowledgements
did not change manifest-based chrome. After binding, two actual
QWindows visibly displayed their initial distinct titles,
`Alpha Title` and `Beta Sibling`. Real keyboard input changed A to
`Revised Longer Title`; 970 actual title-region pixels changed and
B's title region did not change. Content remained unchanged.
The QWindows closed independently and the process exited/reaped normally.
The screenshots and receipt preserve actual native chrome, not a
generated mockup. General Unicode glyph/font availability, title
changes on all apps, modal or broad Qt claims are outside the narrow
title fixture scope. The previously qualified modal profile remains
unchanged and separately reproducible.

`build-candidate.sh` uses exact published SDK and verified completed
QtGui candidate artifacts, qualified LLVM, and new `TITLE_WORK`
directory. The previous modal plugin is not edited. Use
`tests/stage.sh ELF NEW_ISO_DIR` with the separately qualified
disposable desktop overlay and exact title compositor. Then run
`tests/live.py IMAGE NEW_RUN_DIR --os SDK_CHECKOUT --firmware QEMU_DATA`.

An additional real upstream Peg-E checkpoint opens its genuine Game/New
application-modal dialog whose actual chrome now visibly reads
`New Game`. The legal owner board action remained blocked, Cancel
restored the board, ordinary move/Undo worked on a fresh second run,
and the app exited/reaped. The first same-candidate run had an
unqualified immediate Undo screenshot; the second run is explicitly
recorded without general reliability claims. See the app receipt.
