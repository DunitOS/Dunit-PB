# Native QtWidgets QFileDialog local file witness

A separate practical witness for the already-qualified scoped-title
QPA (SDK `9d918085ec4a407ab48611904bf700f1ffd8c858`, integrated
DunitOS `e67be02270214a561257acc76e6bdbd4564be46b`, Dunit-WM
`497616921c5f00e937d5b082e8cfab0154ae10da`). This is upstream
QtWidgets QFileDialog inside the Dunit guest, not a host native dialog
or a stand-in. It explicitly requests Qt's own widget implementation.

The ordinary native fixture creates one exclusive new local guest file
`/tmp/qtpick` with 36 bytes, opens a real application-modal QFileDialog
whose directory is `/tmp`, and the actual listing shows that file and
its size. QEMU sends real keyboard input to the dialog's filename
field and Enter activates Open. QFileDialog reports the exact local
path, the native QFile API reopens it and verifies all 36 bytes, then
removes the fixture. The parent closes normally and the guest process
is reaped. No host filesystem path, prefilled guest fixture file, VFS
shortcut, system capability, or package installation is used.

This is a narrow ordinary generated-local-file test. It does not
qualify every directory, file chooser mode, symlink, permission,
external mount, file system watch/update, IME, clipboard, locale,
arbitrary untrusted file, broad Qt application, GPU, ARM or hardware.
Optional ENOSYS diagnostics are preserved rather than silently removed.

`build-candidate.sh` consumes verified completed QtWidgets artifacts,
explicit exact title QPA input archives and title-integration checkout,
and builds only the witness in a new directory. `tests/stage.sh`
replaces one old declared test app in a disposable desktop overlay
and packs an ISO with the exact title compositor. `tests/live.py`
drives actual QEMU user input and records native receipt.
