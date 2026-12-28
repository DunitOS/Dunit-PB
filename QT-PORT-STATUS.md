# Native Qt 6.12.1 status

The Dunit SDK is the native target. These are source-only, static x86_64
candidates using the pinned LLVM 23.1.5 native C++ runtime. A successful
QEMU witness qualifies the reported behavior, **not all of Qt**, an
installable PBC package, production security, AArch64, or physical hardware.

| Component | Native behavior witnessed | Current boundary |
|---|---|---|
| [QtCore](qtcore/README.md) | QCoreApplication, queued callback/timer, ordinary file/data APIs; [QThreadPool/QPromise/QFuture](qtcore/threadpool/README.md), 64 tasks on two native worker threads | Frozen profile keeps its original feature set; separate QtConcurrent candidate below |
| [Native QProcess opt-in](qtcore/process-native/README.md) | Actual feature-on QtCore; managed direct child, exact async and synchronous stdio/EOF, timeout, immediate exit, same-object restart, native/Qt exit translation and missing executable | Separate opt-in profile; [fresh combined Gui/Widgets and actual CMake/QPA consumer passed](qtcore/process-native/widgets-integration/README.md); no detached processes, shell, redirects, process pipes, arbitrary wait/reentrancy or general desktop integration |
| [Strict QtCore system entropy](qtcore/strict-random/README.md) | Separate Release profile: actual system RNG succeeds with trusted VirtIO source, explicit terminal refusal without trusted source | No random values recorded; no broad cryptographic/HTTPS, physical or combined-GUI security claim |
| [Strict static QtCore migration](qtcore/strict/README.md) | Fresh QtCore on exact strict source/runtime candidate, 1MiB ordinary initial stack + guard, real QCoreApplication callback/timer and exact data checks in both QEMU entropy lanes | Separate unpublished OS/musl stack candidate; no strict QtGui/QML/Quick, ARM, installed baseline or physical claim |
| [Strict combined QProcess + QtConcurrent](qtcore/strict-process-concurrent/README.md) | Both features genuinely ON in one fresh strict-runtime Core; actual managed process and two-worker concurrent fixtures, ordinary initial1MiB stack on trusted-provider QEMU | [Fresh combined GUI/Widgets and strict CMake click/close also passed](qtcore/strict-process-concurrent/widgets-integration/README.md); no crypto/no-provider, detached, broad API/desktop, QML, hardware or ARM claim |
| [QtConcurrent](qtconcurrent/README.md) | Real fresh configuration, ordered 64-value mapped/reduce + run, two native workers and unchanged Core regression | Fresh Core/Gui/Widgets and resources byte-identical; CMake consumer replay passed, individual applications still need qualification |
| [QtGui](qtgui/README.md) | CPU raster, QPainter, generated PNG exact pixels | No native GPU/EGL/Vulkan qualification |
| [Strict QtUiTools](qtuitools/README.md) | Fresh original loader/formbuilder, real .ui widget tree, native XML signal-slot click/label repaint in both QEMU lanes | Built-in trusted generated forms; no dynamic/custom Designer plugins or ARM |
| [Zint Barcode Studio](zint/README.md) | Actual original GUI through installed QtUiTools/Svg/Widgets; native Code128 255/255 and QR 625/625 bits exactly match independent host oracle in both lanes | PNG and GS1 syntax engine off; no export/save/all barcode/ARM claim |
| [Scoped installed Qt developer SDK](qt-sdk/README.md) | Genuine relocated Qt Core/Gui/Widgets and Qml/Quick/Controls Basic/Layouts installed CMake targets, source-tree-independent builds, identical widget and Controls ELFs, real upstream Contact List via installed moc/rcc; six native QEMU lanes PASS | Explicit Dunit static x86 CMake toolchain and external strict sysroot/compiler required; no generic qmake/default toolkit, PBC install, all Qt, ARM or GPU claim |
| [QtWidgets CMake consumer](qtwidgets/cmake-consumer/README.md) | Official generated find_package/targets, native static QPA, actual AUTOMOC/AUTORCC and generated slot in QEMU | Exact completed build tree only, no installed/relocatable SDK or broad third-party ABI claim |
| [Strict QtGui/QtWidgets migration](qtwidgets/strict/README.md) | Fresh matching Core/Gui/Widgets, fresh exact QPA and bridge; real initial-thread 1MiB WId, RCC, moc click and 1703 changed pixels in both QEMU entropy lanes | Separate strict stack source candidate, CPU raster; no strict Quick, full app compatibility, installed baseline or physical/ARM claim |
| [QtWidgets + native QPA](qtgui/qpa/modal/README.md) | Two top-level windows, scoped input/resize, Qt menus, native popup, window/application-modal dialogs, stable Qt identity distinct from native IDs | Mapped role immutability, explicit parent required, no blanket Qt window-system claim |
| [Scoped clipboard QPA](qtgui/qpa/clipboard/README.md) | Real Qt Ctrl+C/V across two ordinary opted-in native processes, exact UTF-8, owner exit clears | Text only, 192-byte cap, no legacy interop or background clipboard claim |
| [Native US/RU keyboard layouts](qtgui/qpa/readback/keyboard-layout-witness/README.md) | Real physical QMP input in two focused Qt surfaces, Cyrillic/Shift/Ctrl+A, unchanged default-US history vs previous WM | Source published in OS/WM main; three earlier candidate QEMU lanes, no live toggle, IME, CapsLock/AltGr or new-kernel matrix claim |
| [Native title QPA](qtgui/qpa/title/README.md) | Initial/update title; scoped sibling unchanged; real Peg-E New Game chrome | Only tested titlebar semantics |
| [Strict QtSvg](qtsvg/strict/README.md) | Fresh static module, actual renderer/image plugin/widget and exact framebuffer in both initial-main lanes | Icon plugin compile only, no broad SVG/GPU/ARM |
| [QtSvg](qtsvg/README.md) | Generated SVG through QSvgRenderer, QSvgWidget and static image plugin | Simple generated shapes only |
| [QtNetwork](qtnetwork/README.md) | Numeric IPv4 TCP and actual HTTP/1.1 with isolated QEMU peer; separate native profile, not combined installed SDK | No TLS, DNS, IPv6, UDP, proxy, server/listen, HTTP/2 or general Internet qualification |
| [QtSql](qtsql/README.md) | QSQLITE in-memory transactions, UTF-8/blob and QSqlQueryModel; [combined installed CMake](qt-sdk/README.md) verified both lanes | File-backed database VFS still blocked; no other drivers |
| [QtXml](qtxml/README.md) | Trusted generated DOM parse/edit/exact serialize; [combined installed CMake](qt-sdk/README.md) verified both lanes | No general XML or hostile-input qualification |
| [Strict QtPrintSupport](qtprintsupport/strict/README.md) | Fresh module, real native QPrinter PDF, exact two pages/text/raster with embedded font, both initial-main lanes | PDF output only; no physical printer/printdialog/preview |
| [QtPrintSupport](qtprintsupport/README.md) | Native QPrinter writes a two-page A4 PDF, independent text and raster checks | No physical printer, CUPS, print dialogs or preview |
| [JPEG QPA-independent plugin](qtjpeg/README.md) | Generated 47×35 RGB encode/decode, Q95/Q75, measured lossy error | Explicit static plugin; no general codec/hostile input claim |
| [WebP QtImageFormats plugin](qtwebp/README.md) | Generated RGB/RGBA lossless roundtrip, all 14,469 channel values exact | No animation, external data or general codec coverage |
| [TIFF QtImageFormats plugin](qttiff/README.md) | Generated RGB/RGBA uncompressed metadata and raw strip pixels exact, decoded premultiplied-alpha representation verified | No general compressed/multipage TIFF coverage |
| [Strict QtQml initial-main interpreter](qtqml/strict/README.md) | Fresh QtQml on strict 4c static runtime; actual same initial pthread and Qt main, 1MiB/4K guard, reactive property 52→84 and JS/GC in both QEMU entropy lanes | Interpreter local nonvisual QML only, no JIT, Quick, GUI/QPA, physical or ARM claim |
| [QtQml](qtqml/README.md) | QJSEngine interpreter and QQmlComponent reactive property on ordinary guarded native worker; both native exit0 | No JIT, Quick, general QML imports or main 64KiB stack support |
| [Strict QtQuick software, ordinary initial main](qtquick/strict/README.md) | Fresh merged strict Qml+Quick; actual normal initial 1MiB/4K guard, owned readback, retained image and real QMP reactive click in both QEMU entropy lanes | Static software renderer only; strict Controls separately qualified; no JIT, GPU, ARM, installed baseline or physical claim |
| [QtQuick software](qtquick/README.md) | Real QtQuick Rectangle/MouseArea, mapped software scene, exact framebuffer colors before/after actual input | Adopted guarded Qt GUI worker; separate owned readback profile verified, Controls/GPU/general imports unqualified |
| [Combined strict QProcess/QtConcurrent + Qml/Quick/Basic Controls](qtquick/combined/README.md) | Fresh 1065 steps against exact combined strict Core/Gui, native QML both lanes, actual GUI click triggers native concurrent worker result151 on main and repaints, both lanes | [Scoped combined installed CMake SDK](qt-sdk/README.md) verified in four native lanes; QProcess separately verified on same Core, not called in this GUI; fresh PrintSupport/Svg/UiTools also qualified through combined installed desktop CMake in both native lanes; no GPU/TLS/ARM claim |
| [Strict Qt Quick Controls Basic and Layouts](qtquickcontrols/strict/README.md) | Fresh 302 build steps; normal initial main, real buttons/RowLayout, actual click and owned software readback in both QEMU lanes | Basic style only; no all Controls/API/GPU/ARM |
| [Strict official Qt Contact List example](qt-contactlist-example/strict/README.md) | Original model and QML, main stack1MiB, actual delegate 43→130, 64,838 changed pixels in both lanes | One interaction; not edit/add/delete/dialog or broad application support |
| [QtQuick Controls Basic and Layouts](qtquickcontrols/README.md) | Real Basic buttons, RowLayout geometry, actual click and owned software readback | Basic style only; no full controls/layout or normal initial-thread claim |
| [Qt Contact List upstream example](qt-contactlist-example/README.md) | Unmodified 6.12.1 QML/model, real ItemDelegate expand, actual model labels visible and framebuffer changed | Official upstream example, not third-party app; no add/edit/remove or normal-initial-thread claim |
| [Strict Notepad](notepad/strict/README.md) | Original application, ordinary initial main, real modal open/edit/Undo/red close in both native lanes; [combined installed desktop CMake](notepad/strict/installed-cmake/README.md) also qualified | No strict save/clipboard/printing, GPU or ARM claim |
| [Notepad](notepad/README.md) | Actual upstream Qt6 editor open local file, edit, pixel-exact Undo, Save As and reopen exact text | Separate two-instance scoped clipboard passed; no reboot persistence/general write/print claim |
| [Pineapple Pictures 1.6.1](pineapple-pictures/README.md) | Actual upstream viewer with native screen fallback, real file dialog and JPEG at 1:1 (117,600 exact RGB pixels), actual 1.25× zoom and clean close | Scoped local generated JPEG; optional Exiv2/DBus off, frameless hint and global cursor not qualified |
| [Strict Peg-E 1.3.7](peg-e/strict/README.md) | Original application, ordinary initial main, real randomized game move, pixel-exact Undo and red close in both native lanes | Static x86 desktop application; no full game/physical/ARM or installed claim |
| [Peg-E](peg-e/README.md), [XaoS](xaos/MODAL.md) | Upstream Qt6 native games/visualization menu, dialogs, actual board move/Undo and actual fractal zoom | Tested application paths only, no full app conformance |
| [QFileDialog](qtwidgets/file-dialog-witness/README.md) | Real dialog lists generated local file, keyboard selects it, exact native QFile read and remove | No broad filesystem, external mount or general chooser claim |

## Next gates

- [Native QProcess blockers](qtcore/QPROCESS-BLOCKERS.md): [Managed-child transport](qtcore/managed-child-witness/README.md) and [opt-in native QProcess](qtcore/process-native/README.md) passed ordinary direct-child workflows; detached launch, additional process modes, and Linux desktop services remain separate.
- [Native cursor position blockers](qtgui/qpa/CURSOR-BLOCKERS.md): real screen geometry exists, but an authenticated initial cursor snapshot is not yet available.
- Broaden ordinary QtWidgets interoperability: larger typed clipboard,
  input composition, additional application workflows, real resize and
  multi-monitor/DPI checks. Use existing scoped native SDK contracts, not X11
  or Wayland as a substitute for missing native behavior.
- Broaden the tested QtQuick software scene and Basic Controls to real
  applications, wider controls/layout, text, animations and normal main-thread startup; never remove guard pages or silently enable a JIT. GPU/RHI
  remains a separate contract and hardware qualification.
- Complete the networking, file-backed DB and print/display prerequisites
  transparently. Preserve fail-closed behavior whenever native functionality
  is unavailable.
- The PBC recipe/container format, native dynamic/shared library loading,
  full installed/relocatable standalone SDK beyond scoped native CMake profiles, and AArch64 builds require their own reproducible
  artifacts and qualification. Do not mix host libraries into Dunit binaries
  or equate a compiled archive with an installed package.

Update this page only with exact source/build/native evidence and link the
corresponding receipts. The checked-in build instructions and generated
qualification records remain the source of truth for each candidate.
