#!/usr/bin/env bash
# Interpreter-only native QtQml candidate. All binaries from official desktop packages are BUILD HOST tools.
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${CANDIDATE_DIR:?qualified exact QtBase}" "${QML_WORK:?new module work directory beneath candidate build}" "${QT_DECLARATIVE_SRC:?official source tarball}"
: "${QT_BASE_HOST:?official matching host package}" "${QT_DECLARATIVE_HOST:?official matching host package}" "${QT_HOST_ICU:?official host ICU package}"
: "${DUNIT_CXX_SDK:?}" "${DUNIT_SYSROOT:?}" "${DUNIT_CXX_RUNTIME_ROOT:?}" "${DUNIT_LLVM_BIN:?}" "${CMAKE_ABI_MODULES:?}" "${CMAKE:?}"
c=$(realpath "$CANDIDATE_DIR"); w=$(realpath -m "$QML_WORK")
case "$w/" in "$c/build/"*) ;; *) exit 2;; esac; [ ! -e "$w" ]
(cd "$c/build"; sha256sum -c "$here/base-libs.sha256"; sha256sum -c "$here/base-resources.sha256")
printf '%s  %s\n' \
 91853e52d7ba958bfd85ea46b5efcf4a3b28b02e7bcd0e7c97a7b797ed6d1ecc "$QT_DECLARATIVE_SRC" \
 4d788ab11c38af56f0d6fead23cf6e133e5fb9c8c31ffe41bfc1df2a21c1dc39 "$QT_BASE_HOST" \
 f1099a9debf5c610ea4d59504dda85b62536febc62e68f47e47cb65c870f08d5 "$QT_DECLARATIVE_HOST" \
 5e2f2e0016e4c3264a2eb38073e65f4a39b7aea8d48424e205551b3ac44c5937 "$QT_HOST_ICU" | sha256sum -c -
mkdir -p "$w/source" "$w/host-ext"
tar xf "$QT_DECLARATIVE_SRC" --strip-components=1 -C "$w/source" --exclude='*/tests' --exclude='*/examples' --exclude='*/doc' --exclude='*/.git'
tar xf "$QT_DECLARATIVE_SRC" --strip-components=1 -C "$w/source" qtdeclarative-everywhere-src-6.12.1/src/qml/doc
(cd "$w/source"; patch -p1 < "$here/patches/0001-dunit-interpreter-only.patch")
python3 "$here/extract-host.py" "$QT_BASE_HOST" "$w/host-ext" qtbase
python3 "$here/extract-host.py" "$QT_DECLARATIVE_HOST" "$w/host-ext" qtdeclarative
python3 "$here/extract-host.py" "$QT_HOST_ICU" "$w/host-ext/lib" icu
cp -an "$c/host/host-prefix/." "$w/host-ext/"
for x in Qt6CoreTools Qt6GuiTools Qt6WidgetsTools Qt6HostInfo Qt6; do
  if [ -d "$c/host/host-prefix/lib/cmake/$x" ]; then
    rm -rf "$w/host-ext/lib/cmake/$x"
    cp -a "$c/host/host-prefix/lib/cmake/$x" "$w/host-ext/lib/cmake/"
  fi
done
python3 "$DUNIT_CXX_SDK/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$DUNIT_SYSROOT" --source-root "$c" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$DUNIT_CXX_RUNTIME_ROOT/libcxx" --libcxxabi-package "$DUNIT_CXX_RUNTIME_ROOT/libcxxabi" --libunwind-package "$DUNIT_CXX_RUNTIME_ROOT/libunwind" --builtins-package "$DUNIT_CXX_RUNTIME_ROOT/builtins" --output "$w/profile"
args=(); for d in "$c"/build/lib/cmake/Qt6*; do [ ! -f "$d/$(basename "$d")Config.cmake" ] || args+=("-D$(basename "$d")_DIR=$d"); done
export LD_LIBRARY_PATH="$w/host-ext/lib"
"$w/host-ext/libexec/qmltyperegistrar" --version
"$CMAKE" -S "$w/source" -B "$w/build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$w/profile/toolchain-runtime.cmake" "${args[@]}" -DCMAKE_PREFIX_PATH="$c/build" -DQT_HOST_PATH="$w/host-ext" -DQT_HOST_PATH_CMAKE_DIR="$w/host-ext/lib/cmake" -DQt6QmlTools_DIR="$w/host-ext/lib/cmake/Qt6QmlTools" -DQT_BUILD_TESTS=OFF -DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_TOOLS_BY_DEFAULT=OFF -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DCMAKE_NO_SYSTEM_FROM_IMPORTED=TRUE -DBUILD_WITH_PCH=OFF -DQT_GENERATE_SBOM=OFF -DFEATURE_qml_jit=OFF -DFEATURE_qml_network=OFF -DFEATURE_qml_debug=OFF -DFEATURE_qml_labs=OFF -DFEATURE_qml_worker_script=OFF -DFEATURE_qml_type_loader_thread=OFF -DFEATURE_qml_designsupport=OFF
mkdir -p "$w/build/src/qml/"{compiler,jsruntime,memory,qml,qmldirparser}
"$CMAKE" --build "$w/build" --target Qml Qml_resources_1 -j2
(cd "$c/build"; sha256sum -c "$here/base-libs.sha256"; sha256sum -c "$here/base-resources.sha256")
sha256sum "$w/build/lib/libQt6Qml.a"
