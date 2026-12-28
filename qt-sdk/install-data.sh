#!/bin/bash
# Extend an already installed exact combined-desktop target with fresh XML and
# one static in-memory SQLite driver. Never mutate the input prefix or host.
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${DUNIT_WORK_ROOT:?isolated workspace}" "${DUNIT_QT_CANDIDATE:?qualified combined-desktop prefix}" "${CANDIDATE_DIR:?exact combined source/build}" "${XML_WORK:?fresh combined QtXml}" "${SQL_WORK:?fresh combined QtSql}" "${CMAKE:?pinned host CMake}"
[ "$#" -eq 1 ] || { echo 'usage: install-data.sh <new data SDK stage>' >&2; exit 2; }
root=$(realpath "$DUNIT_WORK_ROOT"); src=$(realpath "$DUNIT_QT_CANDIDATE"); stage=$(realpath -m "$1"); c=$(realpath "$CANDIDATE_DIR"); x=$(realpath "$XML_WORK"); s=$(realpath "$SQL_WORK")
case "$stage/" in "$root/"*) ;; *) exit 2;; esac; [ "$stage" != "$root" ] && [ ! -e "$stage" ]
(cd "$src"; for pins in combined-artifact-pins.sha256 combined-quick-artifact-pins.sha256 extra-artifact-pins.sha256 uitools-artifact-pins.sha256; do sha256sum -c "$here/$pins"; done)
(cd "$c/build"; sha256sum -c "$here/../qtxml/combined-base-core.sha256")
printf '%s  %s\n' d6775b90f53e7339267122a40f87752ed8731ac45d2a863919a637f238fe0010 "$x/build/lib/libQt6Xml.a" b554b0e651bee388d97aeabba8cada762ad95b17a9ad89809b37760f9cb164ca "$s/build/lib/libQt6Sql.a" f4a1def5968831c3e14aeaec30f1adc33ff56de2bc40745173ec6ff1c6589a68 "$s/build/plugins/sqldrivers/libqsqlite.a" ca536f98a35a2a620d926a7ba7452f7b3a7728d67a62da2ff5e9166f5cf620d4 "$s/sqlite-src/sqlite-autoconf-3550000/libsqlite3-meta.a" | sha256sum -c -
cp -a "$src" "$stage"
for part in . src src/xml; do
  "$CMAKE" -DCMAKE_INSTALL_PREFIX="$stage/target" -DCMAKE_INSTALL_CONFIG_NAME=Release -DCMAKE_INSTALL_LOCAL_ONLY=1 -P "$x/build/$part/cmake_install.cmake"
done
for part in . src src/sql src/plugins/sqldrivers src/plugins/sqldrivers/sqlite; do
  "$CMAKE" -DCMAKE_INSTALL_PREFIX="$stage/target" -DCMAKE_INSTALL_CONFIG_NAME=Release -DCMAKE_INSTALL_LOCAL_ONLY=1 -P "$s/build/$part/cmake_install.cmake"
done
mkdir -p "$stage/target/include/dunit-sqlite3"
q="$s/sqlite-src/sqlite-autoconf-3550000"
cp "$q/"{sqlite3.h,sqlite3ext.h} "$stage/target/include/dunit-sqlite3/"
cp "$q/libsqlite3-meta.a" "$stage/target/lib/"
cp "$here/data-artifact-pins.sha256" "$stage/"
(cd "$stage"; for pins in combined-artifact-pins.sha256 combined-quick-artifact-pins.sha256 extra-artifact-pins.sha256 uitools-artifact-pins.sha256 data-artifact-pins.sha256; do sha256sum -c "$here/$pins"; done)
