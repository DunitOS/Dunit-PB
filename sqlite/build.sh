#!/bin/sh
# Build the official SQLite amalgamation and upstream shell for native Dunit.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC}"
: "${DESTDIR:?set DESTDIR}"
sha=1d9c4569215c99f8e8e1c4a8aa405a89105de45bb1ce010a6bfba9dfa74049e8
url=https://sqlite.org/2026/sqlite-autoconf-3550000.tar.gz
root=sqlite-autoconf-3550000
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_HOST_CC
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src"
if [ -n "${SQLITE_SRC:-}" ]; then
    cp -- "$SQLITE_SRC" "$work/upstream.tar.gz"
else
    curl --proto '=https' -fL "$url" -o "$work/upstream.tar.gz"
fi
printf '%s  %s\n' "$sha" "$work/upstream.tar.gz" | sha256sum -c -
# Cross-check SQLite's published archive and sqlite3.c SHA3-256 values.
python3 - "$work/upstream.tar.gz" "$root" "$work/src" <<'PY'
import hashlib,sys,tarfile
from pathlib import Path
src,root,output=sys.argv[1:]
assert hashlib.sha3_256(Path(src).read_bytes()).hexdigest()=="21ba795069fe2197759d1622c281c299e1953c6640c327bc5604e2b0a8367a27"
with tarfile.open(src) as archive:
    for m in archive.getmembers():
        if not (m.name==root or m.name.startswith(root+"/")) or not (m.isfile() or m.isdir()):
            raise ValueError(f"unexpected source member {m.name}")
    archive.extractall(output,filter="data")
assert hashlib.sha3_256((Path(output)/root/"sqlite3.c").read_bytes()).hexdigest()=="0ec0baba5c3f7d2a1b50193495f90d4336bf218d7d10ee29af0c7dedf16d3156"
PY
cat > "$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
chmod 755 "$work/target-cc"
cd "$work/src/$root"
# Ordinary upstream Unix VFS retains POSIX locks, rollback journaling and
# synchronization. WAL/mmap and external extension loading are deliberately
# omitted, not emulated. No SQLITE_NO_SYNC, unix-none or custom VFS override.
# Shell has the built-in stdio command line, without optional host readline.
flags='-O2 -D_FILE_OFFSET_BITS=64 -ffunction-sections -fdata-sections -DSQLITE_THREADSAFE=1 -DSQLITE_OMIT_LOAD_EXTENSION -DSQLITE_OMIT_WAL -DSQLITE_MAX_MMAP_SIZE=0 -DSQLITE_ENABLE_API_ARMOR -DHAVE_READLINE=0 -DHAVE_EDITLINE=0 -DHAVE_LINENOISE=0 -DSQLITE_NOHAVE_SYSTEM=1'
# The flags are fixed by the reviewed recipe; splitting them is intentional.
# shellcheck disable=SC2086
"$work/target-cc" $flags -c sqlite3.c -o sqlite3.o
"$DUNIT_SYSROOT/bin/x86_64-dunit-ar" rcsD libsqlite3.a sqlite3.o
# shellcheck disable=SC2086
"$work/target-cc" $flags shell.c libsqlite3.a -pthread -lm -Wl,--gc-sections -o sqlite3
install -d "$DESTDIR/app" "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/include" "$DESTDIR/system/share/licenses/sqlite"
install -m 755 sqlite3 "$DESTDIR/app/sqlite3"
install -m 644 libsqlite3.a "$DESTDIR/system/lib/libsqlite3.a"
install -m 644 sqlite3.h sqlite3ext.h "$DESTDIR/system/include/"
# Generate the upstream pkg-config template for the actual native static
# configuration above: math and pthread, no optional zlib/dlopen/ICU link.
python3 - sqlite3.pc.in "$DESTDIR/system/lib/pkgconfig/sqlite3.pc" <<'PC'
import sys
from pathlib import Path
text = Path(sys.argv[1]).read_text()
values = {"@prefix@": "/system", "@exec_prefix@": "${prefix}",
          "@libdir@": "${exec_prefix}/lib", "@includedir@": "${prefix}/include",
          "@PACKAGE_VERSION@": "3.55.0", "@LDFLAGS_MATH@": "-lm",
          "@LDFLAGS_ZLIB@": "", "@LDFLAGS_DLOPEN@": "",
          "@LDFLAGS_PTHREAD@": "-pthread", "@LDFLAGS_ICU@": ""}
for key, value in values.items():
    if text.count(key) != 1:
        raise ValueError(f"unexpected SQLite upstream pc template: {key}")
    text = text.replace(key, value)
if "@" in text:
    raise ValueError("unexpanded SQLite upstream pc template variable")
Path(sys.argv[2]).write_text("\n".join(line.rstrip() for line in text.splitlines()) + "\n")
PC
install -m 644 README.txt "$DESTDIR/system/share/licenses/sqlite/README.txt"
# Preserve the original public-domain dedication from the upstream header.
sed -n '2,9p' sqlite3.h > "$work/LICENSE"
install -m 644 "$work/LICENSE" "$DESTDIR/system/share/licenses/sqlite/LICENSE"
