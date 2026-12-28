#!/bin/bash
set -euo pipefail
: "${CMAKE:?}"; w=$(cd "$(dirname "$0")" && pwd)
"$CMAKE" -S "$w/source" -B "$w/build" -G Ninja \
 -DCMAKE_TOOLCHAIN_FILE="$w/profile/toolchain-runtime.cmake" -UFEATURE_threadsafe-cloexec \
 "-DCMAKE_C_FLAGS:STRING=-D__dunit__=1 -D_GNU_SOURCE=1" "-DCMAKE_CXX_FLAGS:STRING=-D__dunit__=1 -D_GNU_SOURCE=1" \
 -DQT_HOST_PATH="$w/host/host-prefix" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/dunit-qtcore -DBUILD_SHARED_LIBS=OFF \
 -DQT_BUILD_TESTS=OFF -DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_TOOLS_BY_DEFAULT=OFF \
 -DFEATURE_gui=OFF -DFEATURE_widgets=OFF -DFEATURE_network=OFF -DFEATURE_sql=OFF -DFEATURE_dbus=OFF -DFEATURE_concurrent=OFF -DFEATURE_xml=OFF -DFEATURE_testlib=OFF \
 -DFEATURE_icu=OFF -DFEATURE_glib=OFF -DFEATURE_openssl=OFF -DFEATURE_zstd=OFF -DFEATURE_system_pcre2=OFF -DFEATURE_system_zlib=OFF -DFEATURE_ltcg=OFF -DBUILD_WITH_PCH=OFF \
 -DFEATURE_androiddeployqt=OFF -DFEATURE_wasmdeployqt=OFF -DFEATURE_harmonydeployqt=OFF -DFEATURE_qmake=OFF \
 -DFEATURE_library=OFF -DFEATURE_process=OFF -DFEATURE_sharedmemory=OFF -DFEATURE_systemsemaphore=OFF -DFEATURE_permissions=OFF -DFEATURE_posix_shm=OFF -DFEATURE_sysv_shm=OFF -DFEATURE_posix_sem=OFF -DFEATURE_sysv_sem=OFF -DFEATURE_poll_ppoll=OFF -DFEATURE_poll_pollts=OFF \
 -DFEATURE_getentropy=ON -DFEATURE_randomgenerator_disable_fallback=ON -DFEATURE_threadsafe_cloexec=OFF -DFEATURE_accept4=OFF -DFEATURE_dup3=OFF -DDUNIT_QT_SCALAR_X86=ON -DFEATURE_x86intrin=OFF -DQT_GENERATE_SBOM=OFF
