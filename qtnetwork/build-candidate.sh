#!/usr/bin/env bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${CANDIDATE_DIR:?qualified exact QtBase}" "${NETWORK_WORK:?new module work directory beneath candidate build}" "${DUNIT_OS_ROOT:?DunitOS checkout}"
: "${DUNIT_CXX_SDK:?}" "${DUNIT_SYSROOT:?}" "${DUNIT_CXX_RUNTIME_ROOT:?}" "${DUNIT_LLVM_BIN:?}" "${CMAKE_ABI_MODULES:?}" "${CMAKE:?}"
c=$(realpath "$CANDIDATE_DIR"); w=$(realpath -m "$NETWORK_WORK"); os=$(realpath "$DUNIT_OS_ROOT")
[ "$(git -C "$os" rev-parse HEAD)" = 4b6924a931de68aa70dfdf3aea0b607005b75429 ]
case "$w/" in "$c/build/"*) ;; *) exit 2;; esac; [ ! -e "$w" ]
(cd "$c/build"; sha256sum -c "$here/base-core.sha256")
(cd "$c/source"; sha256sum -c "$here/network-source.sha256")
(cd "$os"; sha256sum -c "$here/adapter-source.sha256")
mkdir -p "$w/source/src/3rdparty" "$w/source/src/corelib/global" "$w/build"
cp -a "$c/source/src/network" "$w/source/src/"
cp -a "$c/source/src/3rdparty/libpsl" "$c/source/src/3rdparty/zlib" "$w/source/src/3rdparty/"
cp "$c/source/src/corelib/global/qt_pch.h" "$w/source/src/corelib/global/"
cp "$c/source/.cmake.conf" "$w/source/"
cp "$here/module/CMakeLists.txt" "$w/source/"; cp "$here/module/src-CMakeLists.txt" "$w/source/src/CMakeLists.txt"
(cd "$w/source"; patch -p1 < "$here/patches/0001-dunit-native-network.patch")
python3 "$DUNIT_CXX_SDK/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$DUNIT_SYSROOT" --source-root "$c" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$DUNIT_CXX_RUNTIME_ROOT/libcxx" --libcxxabi-package "$DUNIT_CXX_RUNTIME_ROOT/libcxxabi" --libunwind-package "$DUNIT_CXX_RUNTIME_ROOT/libunwind" --builtins-package "$DUNIT_CXX_RUNTIME_ROOT/builtins" --output "$w/profile"
args=(); for d in "$c"/build/lib/cmake/Qt6*; do [ ! -f "$d/$(basename "$d")Config.cmake" ] || args+=("-D$(basename "$d")_DIR=$d"); done
"$CMAKE" -S "$w/source" -B "$w/build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$w/profile/toolchain-runtime.cmake" "${args[@]}" -DCMAKE_PREFIX_PATH="$c/build" -DQT_HOST_PATH="$c/host/host-prefix" -DQT_BUILD_TESTS=OFF -DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_TOOLS_BY_DEFAULT=OFF -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DCMAKE_NO_SYSTEM_FROM_IMPORTED=TRUE -DBUILD_WITH_PCH=OFF -DQT_GENERATE_SBOM=OFF -DFEATURE_http=ON -DFEATURE_ssl=OFF -DFEATURE_dnslookup=OFF -DFEATURE_libresolv=OFF -DFEATURE_system_proxies=OFF -DFEATURE_networkproxy=OFF -DFEATURE_networkinterface=OFF -DFEATURE_udpsocket=OFF -DFEATURE_sctp=OFF -DFEATURE_localserver=OFF -DFEATURE_networkdiskcache=OFF -DFEATURE_brotli=OFF -DFEATURE_getifaddrs=OFF -DFEATURE_ipv6ifname=OFF -DFEATURE_publicsuffix_qt=ON -DFEATURE_publicsuffix_system=OFF -DFEATURE_topleveldomain=ON
"$CMAKE" --build "$w/build" -j2
cp -a "$os/runtime/dunit-posix-sockets" "$w/adapter"
(cd "$w/adapter"; "$w/profile/dunit-runtime-cc" --target=x86_64-unknown-dunit -Iinclude -std=c17 -O2 -Wall -Wextra -Werror -c socket.c -o socket.o; "$DUNIT_LLVM_BIN/llvm-ar" rcsD libdunit_posix_sockets.a socket.o)
b="$c/build"; s="$w/build";mkdir "$w/fixture"; cp "$here/tests/qt_network_fixture.cpp" "$w/fixture/"
cd "$w/fixture"
"$w/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit -D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_NETWORK_LIB -DQT_NO_DEBUG -I"$b/include" -I"$b/include/QtCore" -I"$s/include" -I"$s/include/QtNetwork" -I"$c/source/mkspecs/dunit-clang" -I"$w/adapter/include" -std=c++20 -O2 -Wall -Wextra -Werror -c qt_network_fixture.cpp -o qt_network_fixture.o
"$w/profile/dunit-runtime-cxx" qt_network_fixture.o -Wl,--start-group "$s/lib/libQt6Network.a" "$w/adapter/libdunit_posix_sockets.a" "$b/lib/libQt6Core.a" "$b/lib/libQt6BundledPcre2.a" "$b/lib/libQt6BundledZLIB.a" -Wl,--end-group -Wl,--no-undefined -o qt_network_fixture
python3 "$os/tools/check_userspace_elf.py" qt_network_fixture
