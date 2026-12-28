# Dunit QtWidgets static CMake consumer profile (opt-in)

Use the actual generated upstream Qt 6.12.1 build-tree package exports and explicit Dunit native static QPA through `DunitQt::Platform`, no edits to frozen QtBase or the native SDK runtime driver. This is a developer workflow on a qualified build tree, not an installed or relocatable Qt SDK and not a host Qt fallback.

```cmake
cmake_minimum_required(VERSION 3.31)
project(MyQtApp LANGUAGES CXX)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
find_package(Qt6 6.12.1 EXACT REQUIRED COMPONENTS Core Gui Widgets)
include("${DUNIT_QT_PLATFORM_FILE}")
add_executable(my_app main.cpp my_widget.h resources.qrc)
target_link_libraries(my_app PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets DunitQt::Platform)
```

The integration target links the two exact published readback QPA archives and supplies `Q_IMPORT_PLUGIN`. Do not separately link/import another QPA. Qt's generated metadata propagates all six Gui/Widgets static resource init objects, bundled native dependencies and native headers. Host moc, rcc, uic tool executables are checked explicitly and never linked into target apps.

1. Build qualified QtWidgets 6.12.1 (`qtwidgets`), static Dunit runtime/LLVM 23.1.5, and `qtgui/qpa/readback`. Keep that completed QtBase source/build directory in place: its generated build-tree exports contain absolute paths.
2. Set `CANDIDATE_DIR`, `DUNIT_CXX_SDK`, `DUNIT_SYSROOT`, `DUNIT_CXX_RUNTIME_ROOT`, `DUNIT_LLVM_BIN`, `CMAKE_ABI_MODULES` (CMake 3.31.6), `READBACK_PLUGIN`, `CLIPBOARD_BRIDGE`. Use a clean project source directory (no symlinks/non-regular files; `sample` is provided). Run `prepare.sh <source-dir> <new-build-dir>` outside the completed QtBase tree and input app. The command stages a copy of app source into the isolated build root and copies only the pinned QPA archives. Original source remains untouched, and the SDK root scope remains the exact QtBase candidate plus the existing driver's ordinary current build directory. It verifies the SDK modules, archive pins and generated runtime fingerprint.
3. Run ordinary CMake 3.31.6/Ninja:

```sh
cmake -S "$out/src" -B "$out" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$out/toolchain.cmake" -DDUNIT_QT_CANDIDATE="$CANDIDATE_DIR"
cmake --build "$out"
```

Default Qt automatic plugin inclusion is explicitly disabled because the frozen candidate's default ICO plugin objects were not built. CMake imported and autogen headers use normal `-I` to preserve the qualified runtime driver's existing flag checks. Exact musl `libm.a` and `libdl.a` are empty compatibility archives; checked native libc provides the static symbols. Only those two link alias tokens are removed from local imported target metadata, not on-disk exports. The driver, QtBase and QPA remain unchanged.

`sample` uses official Qt exports, actual CMake AUTOMOC and AUTORCC, generated slot and exact embedded application bytes. Independent native consumer ELF builds in two distinct paths were byte-identical: d0731930d6caa19c92b4a836415aa9aba6d0ea18e7c886419556de389ccb1a9e, with four native ELF load segments and 66,441 symbols. The new native receipt qualifies this exact app on the documented fresh base: embedded rcc resource exact, real mouse click invokes the generated moc slot, 1,703 label pixels change in an independent framebuffer crop, and normal Exit0/reaped. Not an older build or lost receipt.

For native replay, independently build the ordinary kernel/base at a7603c2e329b67a14c099d9d68acbd5ec20f869c, native WM c7a787762472ce8dcdf7e498dbc8509ca1b083ad with OS d570521eab28c8109678738f56878054e30bb439, and Limine aad3edd370955449717a334f0289dee10e2c5f01. The fresh artifacts are pinned in the receipt (kernel57a3…, WM144394…, init96b0…, peer3b5578…), not the unavailable earlier binary artifacts. Set `DUNIT_NATIVE_BASE`/`DUNIT_WM_ROOT` to those exact fresh base builds; `tests/prepare-template.sh <new-template>` verifies the full reconstructed template manifest. Set `DUNIT_OS_ROOT` to the WM OS snapshot and `DUNIT_TEMPLATE` to that template. `tests/stage.sh "$out/qt_consumer" <new-stage>` pins exact known sample ELF; `tests/live.py <new-stage>/test.iso <new-run> --os "$DUNIT_OS_ROOT" --firmware <qualified-QEMU-firmware>` requires Pillow and real QMP events. The fixture has no extra manifest capabilities.

Only static x86 Dunit Qt Core/Gui/Widgets in the existing qualified build tree is in scope. No installed SDK, arbitrary third-party app compatibility, autouic runtime usage, other Qt modules, dynamic library/plugin loading, GPU or ARM claim.
