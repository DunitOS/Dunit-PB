#!/bin/sh
# Build a native static QtCore, QtGui or QtWidgets candidate; neither is an installable Qt package.
set -eu
: "${QTBASE_SRC:?pinned QtBase release archive}"
: "${QT_HOST_ARCHIVE:?pinned matching host-tools archive}"
: "${DUNIT_CXX_SDK:?Dunit tools/sdk with opt-in native CMake profile}"
: "${DUNIT_ABI_INCLUDE:?Dunit ABI include directory containing approved launch-state header}"
: "${DUNIT_SYSROOT:?qualified Dunit musl sysroot}"
: "${DUNIT_CXX_RUNTIME_ROOT:?qualified static runtime packages}"
: "${DUNIT_LLVM_BIN:?LLVM 23.1.5 bin}"
: "${CMAKE:?upstream CMake 3.31.6 binary}"
: "${CMAKE_ABI_MODULES:?matching Modules directory}"
: "${CANDIDATE_DIR:?new output directory, no installation}"
case "$CANDIDATE_DIR" in /*) ;; *) echo "absolute candidate directory required" >&2; exit 1;; esac
[ ! -e "$CANDIDATE_DIR" ] || { echo "candidate directory already exists" >&2; exit 1; }
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
export DUNIT_LLVM_BIN
component=${DUNIT_QT_COMPONENT:-Core}
widgets=OFF
case "$component" in
    Core) set -- -DFEATURE_gui=OFF ;;
    Gui|Widgets)
        gui_here="$here/../qtgui"
        if [ "$component" = Widgets ]; then widgets=ON; fi
        set -- -DFEATURE_gui=ON -DQT_QPA_DEFAULT_PLATFORM=dunit -DQT_QPA_PLATFORMS=dunit \
            -DINPUT_opengl=no -DFEATURE_opengl=OFF -DFEATURE_vulkan=OFF -DFEATURE_egl=OFF \
            -DFEATURE_xcb=OFF -DFEATURE_wayland=OFF -DFEATURE_xlib=OFF -DFEATURE_fontconfig=OFF \
            -DFEATURE_freetype=ON -DFEATURE_system_freetype=OFF -DFEATURE_harfbuzz=ON \
            -DFEATURE_system_harfbuzz=OFF -DFEATURE_png=ON -DFEATURE_system_png=OFF \
            -DFEATURE_jpeg=OFF -DFEATURE_gif=OFF -DFEATURE_libinput=OFF -DFEATURE_evdev=OFF \
            -DFEATURE_xkbcommon=OFF -DFEATURE_linuxfb=OFF -DFEATURE_vnc=OFF \
            -DFEATURE_sessionmanager=OFF -DFEATURE_accessibility=ON ;;
    *) echo "unsupported Qt component: $component" >&2; exit 1 ;;
esac
printf '%s  %s\n' cd837bb9fd631e20439a04eaa0c2f252f19ad92fdf5adf10229d0fbc2fab2d53 "$QTBASE_SRC" \
    5899353ecfe8ba14012e776914b6d21f539c1cdba3a1710ee6f7d370b2c92581 "$QT_HOST_ARCHIVE" | sha256sum -c -
[ "$("$CMAKE" --version | head -n1)" = 'cmake version 3.31.6' ]
mkdir -p "$CANDIDATE_DIR/build" "$CANDIDATE_DIR/source" "$CANDIDATE_DIR/host"
work=$(CDPATH= cd -- "$CANDIDATE_DIR" && pwd)
tar xJf "$QTBASE_SRC" --strip-components=1 -C "$work/source"
tar xzf "$QT_HOST_ARCHIVE" -C "$work/host"
(cd "$work/source"
 patch -p1 < "$here/patches/0001-dunit-native-core.patch"
 patch -p1 < "$here/patches/0002-refuse-unattested-launch.patch"
 patch -p1 < "$here/patches/0003-reproducible-mime-gzip.patch"
 patch -p1 < "$here/patches/0004-use-native-launch-attestation.patch"
 if [ "$component" != Core ]; then
     patch -p1 < "$gui_here/patches/0005-dunit-gui-compiler-profile.patch"
 fi
 if [ "$component" = Widgets ]; then
     patch -p1 < "$here/../qtwidgets/patches/0006-dunit-widgets-profile.patch"
 fi)
# Stage exact approved public ABI header as a normal project input. Do not
# mutate the frozen C++ runtime sysroot or pretend an old kernel supports it.
printf '%s  %s\n' 8967c169b198c67bba96782b0bee12d33ebba0f07295588241ec98fea06a176c "$DUNIT_ABI_INCLUDE/dunit/abi_query.h" | sha256sum -c -
mkdir "$work/source/src/corelib/dunit"
cp "$DUNIT_ABI_INCLUDE/dunit/abi_query.h" "$work/source/src/corelib/dunit/abi_query.h"
python3 "$DUNIT_CXX_SDK/dunit_cxx_runtime_project.py" --mode static \
    --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" \
    --sysroot "$DUNIT_SYSROOT" --source-root "$work/source" --llvm-bin "$DUNIT_LLVM_BIN" \
    --libcxx-package "$DUNIT_CXX_RUNTIME_ROOT/libcxx" --libcxxabi-package "$DUNIT_CXX_RUNTIME_ROOT/libcxxabi" \
    --libunwind-package "$DUNIT_CXX_RUNTIME_ROOT/libunwind" --builtins-package "$DUNIT_CXX_RUNTIME_ROOT/builtins" \
    --output "$work/profile"
python3 - "$here/runtime-inputs.json" "$work/profile/runtime.json" <<'PY'
import json,sys
from pathlib import Path
expected=json.loads(Path(sys.argv[1]).read_text())
actual=json.loads(Path(sys.argv[2]).read_text())
if {k:actual.get(k) for k in expected} != expected:
    raise SystemExit('unqualified QtCore runtime/profile inputs')
PY
"$CMAKE" -S "$work/source" -B "$work/build" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$work/profile/toolchain-runtime.cmake" \
    -UFEATURE_threadsafe-cloexec \
    "-DCMAKE_C_FLAGS:STRING=-D__dunit__=1 -D_GNU_SOURCE=1" \
    "-DCMAKE_CXX_FLAGS:STRING=-D__dunit__=1 -D_GNU_SOURCE=1" \
    -DQT_HOST_PATH="$work/host/host-prefix" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/dunit-qtcore -DBUILD_SHARED_LIBS=OFF \
    -DQT_BUILD_TESTS=OFF -DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_TOOLS_BY_DEFAULT=OFF \
    "$@" "-DFEATURE_widgets=$widgets" -DFEATURE_network=OFF -DFEATURE_sql=OFF \
    -DFEATURE_dbus=OFF -DFEATURE_concurrent=OFF -DFEATURE_xml=OFF -DFEATURE_testlib=OFF \
    -DFEATURE_icu=OFF -DFEATURE_glib=OFF -DFEATURE_openssl=OFF -DFEATURE_zstd=OFF \
    -DFEATURE_system_pcre2=OFF -DFEATURE_system_zlib=OFF -DFEATURE_ltcg=OFF -DBUILD_WITH_PCH=OFF \
    -DFEATURE_androiddeployqt=OFF -DFEATURE_wasmdeployqt=OFF -DFEATURE_harmonydeployqt=OFF -DFEATURE_qmake=OFF \
    -DFEATURE_library=OFF -DFEATURE_process=OFF -DFEATURE_sharedmemory=OFF -DFEATURE_systemsemaphore=OFF \
    -DFEATURE_permissions=OFF -DFEATURE_posix_shm=OFF -DFEATURE_sysv_shm=OFF -DFEATURE_posix_sem=OFF \
    -DFEATURE_sysv_sem=OFF -DFEATURE_poll_ppoll=OFF -DFEATURE_poll_pollts=OFF \
    -DFEATURE_threadsafe_cloexec=OFF -DFEATURE_accept4=OFF -DFEATURE_dup3=OFF \
    -DDUNIT_QT_SCALAR_X86=ON -DFEATURE_x86intrin=OFF -DQT_GENERATE_SBOM=OFF
# Ninja may start another compile before its generated include directories
# are created. Create only empty directories, never substitute generated files.
mkdir -p "$work/build/src/corelib/Core_autogen/include" "$work/build/src/corelib/.rcc"
if [ "$component" != Core ]; then
    mkdir -p "$work/build/src/gui/Gui_autogen/include" "$work/build/src/gui/.rcc"
    if [ "$component" = Widgets ]; then
        mkdir -p "$work/build/src/widgets/Widgets_autogen/include" "$work/build/src/widgets/.rcc"
    fi
    ninja -C "$work/build" -j "${JOBS:-4}" "$component"
    cd "$work/build"
    cp "$gui_here/tests/qtgui_raster.cpp" .
    "$work/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit \
        -D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_GUI_LIB -DQT_NO_DEBUG \
        -Iinclude -Iinclude/QtGui -Iinclude/QtCore -I../source/mkspecs/dunit-clang \
        -std=c++20 -O2 -Wall -Wextra -Werror -c qtgui_raster.cpp -o qtgui_raster.o
    "$work/profile/dunit-runtime-cxx" qtgui_raster.o -Wl,--start-group \
        lib/libQt6Gui.a lib/libQt6Core.a lib/libQt6BundledFreetype.a lib/libQt6BundledHarfbuzz.a \
        lib/libQt6BundledLibpng.a lib/libQt6BundledPcre2.a lib/libQt6BundledZLIB.a \
        -Wl,--end-group -Wl,--no-undefined -o qtgui_raster
    sha256sum lib/libQt6Gui.a lib/libQt6Core.a lib/libQt6BundledFreetype.a \
        lib/libQt6BundledHarfbuzz.a lib/libQt6BundledLibpng.a lib/libQt6BundledPcre2.a \
        lib/libQt6BundledZLIB.a qtgui_raster > "$work/artifacts.sha256"
    if [ "$component" = Widgets ]; then
        sha256sum lib/libQt6Widgets.a >> "$work/artifacts.sha256"
    fi
    if [ "$component" = Widgets ]; then
        printf '%s\n' 'Experimental QtWidgets libraries only; build the separate native QPA and witness before qualification.'
    else
        printf '%s\n' 'Experimental QtGui raster library only; native guest verification required; no QPA/GUI window or installed Qt package.'
    fi
    exit 0
fi
ninja -C "$work/build" -j "${JOBS:-4}" Core
cd "$work/build"
for name in qtcore_library qtcore_launch_refusal qtcore_app; do
    cp "$here/tests/$name.cpp" .
    "$work/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit \
        -D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_NO_DEBUG \
        -Iinclude -Iinclude/QtCore -I../source/mkspecs/dunit-clang -I../source/src/3rdparty/double-conversion \
        -std=c++20 -O2 -Wall -Wextra -c "$name.cpp" -o "$name.o"
    "$work/profile/dunit-runtime-cxx" "$name.o" lib/libQt6Core.a \
        lib/libQt6BundledPcre2.a lib/libQt6BundledZLIB.a -Wl,--no-undefined -o "$name"
done
cp "$here/tests/qtcore_old_launch.c" .
"$work/profile/dunit-runtime-cc" --target=x86_64-unknown-dunit -I../source/src/corelib -std=c17 -O2 -Wall -Wextra -Werror -c qtcore_old_launch.c -o qtcore_old_launch.o
"$work/profile/dunit-runtime-cc" qtcore_old_launch.o -Wl,--no-undefined -o qtcore_old_launch
sha256sum lib/libQt6Core.a lib/libQt6BundledPcre2.a lib/libQt6BundledZLIB.a \
    qtcore_library qtcore_launch_refusal qtcore_app qtcore_old_launch > "$work/artifacts.sha256"
printf '%s\n' 'Experimental QtCore build only; native guest verification required; no installed Qt package.'
