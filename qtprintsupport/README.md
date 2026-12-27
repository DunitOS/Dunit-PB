# QtPrintSupport 6.12.1 native x86 static candidate

This is a narrow static Dunit SDK build for explicit PDF file output, not a fully
qualified production package. It uses the official QtBase 6.12.1 source
(archive SHA256 cd837bb9fd631e20439a04eaa0c2f252f19ad92fdf5adf10229d0fbc2fab2d53),
exact already-qualified QtCore/Gui/Widgets archives and six existing resources,
with unchanged hashes checked before and after the isolated module build.
The standalone module wrapper imports those archives and builds original
PrintSupport source, with one Dunit-static exception flag correction in CMake
matching the qualified native runtime compiler profile. No changes to SDK,
Qt core libraries, kernel or default desktop configuration were needed.
CUPS, printdialog and printpreviewwidget explicitly disabled; printpreviewdialog
disabled as a dependent feature. No host C++ libraries in the native executable.

Set the same environment as QtBase native build, then `PRINT_WORK` to a new
directory under the exact candidate build and run `build-candidate.sh`. Original
PrintSupport sources are selected from this exact QtBase source directory, with
per-file hashes. `tests/build-fixture.sh` links the actual native Qt static QPA,
using exact modal-identity candidate pins and the existing print support archive.
`tests/pack-fixture.sh` accepts the already-qualified minimal base and GUI overlay
template from the ordinary native GUI proof, stages the exact V3 WM and a
disposable auto-start application config, and creates a test-only image.
`tests/live.py` drives native QEMU BIOS 2 vCPU without networking, and checks
ordinary clean process exit/reap and independent host PDF metadata/text/raster.
This source recipe was executed in the original paths; an alternate-checkout
rebuild has not been independently repeated.

Actual tested result: native QApplication, QPrinter PDF output, 72 dpi A4,
QPainter with embedded original DejaVu Sans font, two pages with distinct text
and rectangular fill colors. Actual bytes saved to a native temporary file
are read via QFile then removed; fixture exports a sequence of base64 chunks
with the actual SHA256. Host reconstructs all bytes, verifies exact length/hash,
checks two A4 pages with pdfinfo, independently extracts the marker on each page
with pdftotext and verifies distinct exact RGB pixels in PDF raster output with
pdftoppm. The generated test PDF is 10,866 bytes; guest exits zero and compositor
reaps the client. No physical printing, CUPS/device discovery, print dialogs,
preview, general PDF conformance, hostile input, performance, ARM or hardware
qualification is implied. Generated document only; no production files written.
