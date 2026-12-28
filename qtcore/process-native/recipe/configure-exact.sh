#!/bin/bash
set -euo pipefail
c=$(realpath "$1"); w=$(realpath "$2")
"${CMAKE:?}" -S "$c/source" -B "$w/build" -G Ninja \
 -DCMAKE_TOOLCHAIN_FILE="$c/profile/toolchain-runtime.cmake" -UFEATURE_threadsafe-cloexec \
 "-DCMAKE_C_FLAGS:STRING=-D__dunit__=1 -D_GNU_SOURCE=1" "-DCMAKE_CXX_FLAGS:STRING=-D__dunit__=1 -D_GNU_SOURCE=1" \
 -DQT_HOST_PATH="$c/host/host-prefix" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/dunit-qtcore -DBUILD_SHARED_LIBS=OFF \
 -DQT_BUILD_TESTS=OFF -DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_TOOLS_BY_DEFAULT=OFF \
 -DFEATURE_gui=ON -DQT_QPA_DEFAULT_PLATFORM=dunit -DQT_QPA_PLATFORMS=dunit \
 -DINPUT_opengl=no -DFEATURE_opengl=OFF -DFEATURE_vulkan=OFF -DFEATURE_egl=OFF \
 -DFEATURE_xcb=OFF -DFEATURE_wayland=OFF -DFEATURE_xlib=OFF -DFEATURE_fontconfig=OFF \
 -DFEATURE_freetype=ON -DFEATURE_system_freetype=OFF -DFEATURE_harfbuzz=ON -DFEATURE_system_harfbuzz=OFF -DFEATURE_png=ON -DFEATURE_system_png=OFF \
 -DFEATURE_jpeg=OFF -DFEATURE_gif=OFF -DFEATURE_libinput=OFF -DFEATURE_evdev=OFF \
 -DFEATURE_xkbcommon=OFF -DFEATURE_linuxfb=OFF -DFEATURE_vnc=OFF -DFEATURE_sessionmanager=OFF -DFEATURE_accessibility=ON \
 -DFEATURE_widgets=ON -DFEATURE_network=OFF -DFEATURE_sql=OFF -DFEATURE_dbus=OFF -DFEATURE_concurrent=OFF -DFEATURE_xml=OFF -DFEATURE_testlib=OFF \
 -DFEATURE_icu=OFF -DFEATURE_glib=OFF -DFEATURE_openssl=OFF -DFEATURE_zstd=OFF -DFEATURE_system_pcre2=OFF -DFEATURE_system_zlib=OFF -DFEATURE_ltcg=OFF -DBUILD_WITH_PCH=OFF \
 -DFEATURE_androiddeployqt=OFF -DFEATURE_wasmdeployqt=OFF -DFEATURE_harmonydeployqt=OFF -DFEATURE_qmake=OFF \
 -DFEATURE_library=OFF -DFEATURE_process=ON -DFEATURE_sharedmemory=OFF -DFEATURE_systemsemaphore=OFF -DFEATURE_permissions=OFF -DFEATURE_posix_shm=OFF -DFEATURE_sysv_shm=OFF -DFEATURE_posix_sem=OFF -DFEATURE_sysv_sem=OFF -DFEATURE_poll_ppoll=OFF -DFEATURE_poll_pollts=OFF \
 -DFEATURE_threadsafe_cloexec=OFF -DFEATURE_accept4=OFF -DFEATURE_dup3=OFF -DDUNIT_QT_SCALAR_X86=ON -DFEATURE_x86intrin=OFF -DQT_GENERATE_SBOM=OFF
