# Native scoped Qt text clipboard candidate

Separate static QtWidgets 6.12.1 QPA candidate on the stable-WId
modal and scoped-title profile, using published DunitOS
`d570521eab28c8109678738f56878054e30bb439` and Dunit-WM
`c7a787762472ce8dcdf7e498dbc8509ca1b083ad`. It offers optional native scoped
text clipboard (bit 8), requiring multi+screen. Existing XFR1 is
deliberately incompatible with the multi route and is not bridged.
The native scoped selection is shared by opted-in connections on
the graphical seat; the publishing connection owns its lifetime.
The selection survives ordinary focus changes but clears when its
publishing connection disconnects. Empty text explicitly clears.
Every set/get requires the exact current mapped focused native
surface authenticated by the compositor. Numeric surface IDs are
only meaningful within the authenticated connection.

The QPA overrides Qt's default in-process clipboard implementation
even when bit8 is unavailable, making the Clipboard mode unsupported
instead of showing a fake successful fallback. Only ordinary
Clipboard mode is implemented (not Selection or FindBuffer).
Plain text is the only supported representation. Text above 192 UTF-8
bytes, invalid UTF-8 or embedded NUL is refused; it is never
silently truncated. The bridge takes immutable bounded buffers and
never retains application pointers. Publication succeeds only on
native acknowledgement. Each QPA clipboard read uses a fresh native
request for current focused surface; a retained QMimeData object only
satisfies Qt pointer lifetime after the authenticated read and is
never an authoritative cache. No ownership query or background
clipboard-change broadcast is claimed; only own ACKed publication
emits the Qt change signal. No clipboard payload logging is added.

The actual independent native fixture runs two distinct QtWidgets
processes, each with a genuine QLineEdit. Real Ctrl+A / Ctrl+C in
the sender publishes UTF-8 text containing Cyrillic; actual Ctrl+V
in the receiver reads the exact 32 bytes. The two processes have
the same numerical native surface object ID but different sessions.
After ordinary source close and confirmed exit/reap, the receiver
clears its local input and performs a new paste which correctly
returns empty. It then exits/reaps. No process-local imitation,
host clipboard, legacy SDK XFR1 interoperation, arbitrary MIME,
file transfer, DnD, large text, persistent clipboard, other sessions,
broad Qt application, or hardware/ARM claim.

Native production compositor bytes are identical to the private
witness test. Existing secure legacy XFR1 uses its unchanged
separate contract and has its own native regression receipt; no
legacy-to-scoped sharing is implemented.

`build-candidate.sh` consumes the exact published SDK checkout,
verified completed QtWidgets candidate with six measured static
resource init objects, qualified LLVM, and new `CLIPBOARD_WORK`
directory. It does not modify the title/modal candidate or the Qt
build. `tests/stage.sh ELF NEW_ISO_DIR` copies the separately qualified
scoped clipboard desktop fixture overlay and installs two distinct
ordinary GUI app IDs using the exact same Qt test binary.
`tests/live.py IMAGE NEW_RUN_DIR --os SDK_CHECKOUT --firmware QEMU_DATA`
drives real QEMU Ctrl+C/Ctrl+V and verifies exact native data, owner
disconnect behavior and distinct process exits.
