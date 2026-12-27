# Native single-window Qt QPA candidate

Build the sibling QtGui raster candidate first; then run this directory's
`build-candidate.sh` with that exact `CANDIDATE_DIR`, LLVM bin, and the pinned
DunitOS checkout. Rust nightly 6f5af70d5 (rust-src) is required. The private
bridge is compiled from source and sealed to eight declared C entry points.
The platform plugin is built with Qt's matching host moc and linked statically.
No user application main() hook, Linux display server, host window, or framebuffer
lease is used. It obtains real authenticated screen info before creating a
native DWM surface. A compositor without negotiated ScreenInfo is refused.

Current verified scope: one XRGB raster top-level per process, actual
QGuiApplication/QWindow, QPainter text/rectangles, shared-buffer presentation,
left mouse and ASCII A-key input, compositor maximize/restore and close.
The Rust bridge additionally refuses stale geometry rather than presenting a
wrong-sized frame, handles positively negotiated screen updates and passes
the native resize recovery fixture. Native tests include 1/2 vCPU QEMU.

Explicit limits: no multi-window, native child windows, popup/transient
surfaces, absolute window/cursor placement, programmatic resize, hide/reopen,
native clipboard/drag/drop, input method, full keyboard/button mapping,
dynamic DPI, physical display metrics, GPU or QtWidgets qualification.
Qt's mandatory global input coordinate field is local-origin only in this
limited profile; it is not the compositor's absolute desktop coordinate.
Only native left-button press/release is translated; unsupported operations
are not asserted successful. The fixture is a qualification program, not
a port of an upstream Linux application. A separate QPA evolution is needed
for those APIs before general app compatibility. Optional musl syscalls
brk, readlink, statx and sched_getaffinity return unsupported in the actual
guest; no identity fallback or privilege grant is introduced.

Reproducibility: the C++ platform plugin, sealed Rust bridge, and final
linked qualification ELF matched across the replay. The Rust build preserves
normalized diagnostic paths, keeps the path dependencies below one Cargo
manifest, and uses deterministic archive ordering. The locked Rust sources
and toolchain must be present in the offline Cargo cache.

The later [native modal and stable identity profile](modal/README.md)
qualifies both modal scopes and real upstream Peg-E and XaoS interactions.

The later [scoped native title profile](title/README.md) delivers actual Qt
window title updates, with the Peg-E New Game dialog visual receipt.

The later [scoped text clipboard profile](clipboard/README.md) qualifies actual
copy/paste between two native Qt processes, with explicit text and lifetime limits.

[Owned software backing-store snapshot](readback/README.md) is a separately
verified derivative for actual QtQuick window readback, not screen capture.
