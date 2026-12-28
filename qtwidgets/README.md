# QtWidgets 6.12.1 native candidate

Build with the same pinned upstream source, exact Qt host tools, Dunit native
C++ runtime, CMake and SDK inputs as [QtCore](../qtcore/README.md), plus
`DUNIT_OS_ROOT` at the pinned native screen-contract revision with the
Rust toolchain and offline dependencies from [QPA](../qtgui/qpa/README.md).
`build-candidate.sh` builds QtCore, QtGui, QtWidgets and the actual Dunit QPA
plugin and Rust bridge, including the six generated static resource init objects.
No package install is carried out.

The Dunit C++ profile has no locale-dependent iostreams. A narrow upstream
diagnostic prints the same signed ASCII integers without stringstream;
two other source diagnostics retain source filename and line without an
absolute build directory. No rendering, input or application behavior is
substituted. The two independent builds, with normalized diagnostic paths,
produce identical libraries, resource objects and the final linked fixture.

Native QEMU tests displayed a real QWidget, QLineEdit and QPushButton with
the actual desktop compositor, injected input A and clicked the button,
then closed cleanly. The screen contract and QtGui raster/QPA proof are
separate. Peg-E 1.3.7 is the first actual upstream application candidate,
not the widget fixture. See [Peg-E](../peg-e/README.md).

The Dunit QPA remains intentionally single native top-level; multi-window,
modal dialogs, popups, clipboard, system theme sync, full POSIX, network,
GPU, ARM and physical hardware are not qualified by this stage. No
installed SDK package or broad Qt compatibility claim.

A separately pinned [QtPrintSupport candidate](../qtprintsupport/README.md)
qualifies native QPrinter output of a generated two-page PDF.

[Native QFileDialog local file witness](file-dialog-witness/README.md)
qualifies actual file listing, user selection and exact QFile read/remove.

[Native static CMake consumer workflow](cmake-consumer/README.md) uses official
Qt6 find_package targets, CMake AUTOMOC/AUTORCC, and explicit Dunit QPA.
