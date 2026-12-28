#!/usr/bin/env bash
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${CANDIDATE_DIR:?qualified exact QtBase}" "${SQL_WORK:?new module work directory beneath candidate build}" "${DUNIT_OS_ROOT:?DunitOS checkout}"
: "${DUNIT_CXX_SDK:?}" "${DUNIT_SYSROOT:?}" "${DUNIT_CXX_RUNTIME_ROOT:?}" "${DUNIT_LLVM_BIN:?}" "${CMAKE_ABI_MODULES:?}" "${CMAKE:?}"
: "${SQLITE_SRC:?official SQLite 3.55.0 source archive}"
SQLITE_SRC=$(realpath "$SQLITE_SRC")
c=$(realpath "$CANDIDATE_DIR"); w=$(realpath -m "$SQL_WORK"); os=$(realpath "$DUNIT_OS_ROOT")
case "$w/" in "$c/build/"*) ;; *) exit 2;; esac; [ ! -e "$w" ]
[[ "${DUNIT_QT_CORE_PROFILE:-legacy}" == legacy || "${DUNIT_QT_CORE_PROFILE:-legacy}" == combined ]]
if [ "${DUNIT_QT_CORE_PROFILE:-legacy}" = combined ]; then
  (cd "$c/build"; sha256sum -c "$here/../qtxml/combined-base-core.sha256")
else
  (cd "$c/build"; sha256sum -c "$here/base-core.sha256")
fi
(cd "$c/source"; sha256sum -c "$here/qt-source.sha256")
mkdir -p "$w/source/src/plugins/sqldrivers" "$w/source/src/corelib/global" "$w/sqlite-src" "$w/build"
cp -a "$c/source/src/sql" "$w/source/src/"
cp -a "$c/source/src/plugins/sqldrivers/sqlite" "$w/source/src/plugins/sqldrivers/"
cp "$c/source/src/plugins/sqldrivers/configure.cmake" "$w/source/src/plugins/sqldrivers/"
cp "$c/source/src/corelib/global/qt_pch.h" "$w/source/src/corelib/global/"
cp "$c/source/.cmake.conf" "$w/source/"
cp "$here/module/CMakeLists.txt" "$w/source/"; cp "$here/module/src-CMakeLists.txt" "$w/source/src/CMakeLists.txt"; cp "$here/module/sqldrivers-CMakeLists.txt" "$w/source/src/plugins/sqldrivers/CMakeLists.txt"
(cd "$w/source"; patch -p1 < "$here/patches/0001-dunit-native-sql.patch")
printf '%s  %s\n' 1d9c4569215c99f8e8e1c4a8aa405a89105de45bb1ce010a6bfba9dfa74049e8 "$SQLITE_SRC" | sha256sum -c -
python3 - "$SQLITE_SRC" "$w/sqlite-src" <<'PY'
from pathlib import Path
import hashlib,sys,tarfile
src=Path(sys.argv[1]);out=Path(sys.argv[2])
assert hashlib.sha3_256(src.read_bytes()).hexdigest()=="21ba795069fe2197759d1622c281c299e1953c6640c327bc5604e2b0a8367a27"
with tarfile.open(src) as tar:
 for m in tar.getmembers():
  assert m.name.startswith("sqlite-autoconf-3550000") and (m.isdir() or m.isfile())
 tar.extractall(out,filter='data')
assert hashlib.sha3_256((out/'sqlite-autoconf-3550000/sqlite3.c').read_bytes()).hexdigest()=="0ec0baba5c3f7d2a1b50193495f90d4336bf218d7d10ee29af0c7dedf16d3156"
PY
python3 "$DUNIT_CXX_SDK/dunit_cxx_runtime_project.py" --mode static --cmake-static-native --cmake-abi-modules "$CMAKE_ABI_MODULES" --sysroot "$DUNIT_SYSROOT" --source-root "$c" --llvm-bin "$DUNIT_LLVM_BIN" --libcxx-package "$DUNIT_CXX_RUNTIME_ROOT/libcxx" --libcxxabi-package "$DUNIT_CXX_RUNTIME_ROOT/libcxxabi" --libunwind-package "$DUNIT_CXX_RUNTIME_ROOT/libunwind" --builtins-package "$DUNIT_CXX_RUNTIME_ROOT/builtins" --output "$w/profile"
q="$w/sqlite-src/sqlite-autoconf-3550000"
(cd "$q"; "$w/profile/dunit-runtime-cc" --target=x86_64-unknown-dunit -std=c17 -D_GNU_SOURCE=1 -O2 -D_FILE_OFFSET_BITS=64 -ffunction-sections -fdata-sections -DSQLITE_THREADSAFE=1 -DSQLITE_OMIT_LOAD_EXTENSION -DSQLITE_OMIT_WAL -DSQLITE_MAX_MMAP_SIZE=0 -DSQLITE_ENABLE_API_ARMOR -DSQLITE_ENABLE_COLUMN_METADATA -DHAVE_READLINE=0 -DHAVE_EDITLINE=0 -DHAVE_LINENOISE=0 -DSQLITE_NOHAVE_SYSTEM=1 -c sqlite3.c -o sqlite3-meta.o; "$DUNIT_LLVM_BIN/llvm-ar" rcsD libsqlite3-meta.a sqlite3-meta.o)
args=(); for d in "$c"/build/lib/cmake/Qt6*; do [ ! -f "$d/$(basename "$d")Config.cmake" ] || args+=("-D$(basename "$d")_DIR=$d"); done
"$CMAKE" -S "$w/source" -B "$w/build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$w/profile/toolchain-runtime.cmake" "${args[@]}" -DCMAKE_PREFIX_PATH="$c/build" -DQT_HOST_PATH="$c/host/host-prefix" -DQT_BUILD_TESTS=OFF -DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_TOOLS_BY_DEFAULT=OFF -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DCMAKE_NO_SYSTEM_FROM_IMPORTED=TRUE -DBUILD_WITH_PCH=OFF -DQT_GENERATE_SBOM=OFF -DFEATURE_sqlmodel=ON -DFEATURE_sql_sqlite=ON -DFEATURE_system_sqlite=ON -DFEATURE_sql_db2=OFF -DFEATURE_sql_ibase=OFF -DFEATURE_sql_mysql=OFF -DFEATURE_sql_oci=OFF -DFEATURE_sql_odbc=OFF -DFEATURE_sql_psql=OFF -DFEATURE_sql_mimer=OFF -DSQLite3_INCLUDE_DIR="$q" -DSQLite3_LIBRARY="$q/libsqlite3-meta.a"
"$CMAKE" --build "$w/build" -j2
b="$c/build"; s="$w/build"; mkdir "$w/fixture"; cp "$here/tests/qt_sql_fixture.cpp" "$w/fixture/"
cd "$w/fixture"
"$w/profile/dunit-runtime-cxx" --target=x86_64-unknown-dunit -D__dunit__=1 -D_GNU_SOURCE=1 -DQT_CORE_LIB -DQT_SQL_LIB -DQT_NO_DEBUG -I"$b/include" -I"$b/include/QtCore" -I"$s/include" -I"$s/include/QtSql" -I"$c/source/mkspecs/dunit-clang" -std=c++20 -O2 -Wall -Wextra -Werror -c qt_sql_fixture.cpp -o qt_sql_fixture.o
"$w/profile/dunit-runtime-cxx" qt_sql_fixture.o -Wl,--start-group "$s/plugins/sqldrivers/libqsqlite.a" "$s/lib/libQt6Sql.a" "$q/libsqlite3-meta.a" "$b/lib/libQt6Core.a" "$b/lib/libQt6BundledPcre2.a" "$b/lib/libQt6BundledZLIB.a" -Wl,--end-group -Wl,--no-undefined -o qt_sql_fixture
python3 "$os/tools/check_userspace_elf.py" qt_sql_fixture

if [ "${DUNIT_QT_CORE_PROFILE:-legacy}" = combined ]; then
  (cd "$c/build"; sha256sum -c "$here/../qtxml/combined-base-core.sha256")
else
  (cd "$c/build"; sha256sum -c "$here/base-core.sha256")
fi
