#!/bin/sh
# Native scalar single-threaded libwavpack; no DSD, legacy or CLI.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC}"
: "${DESTDIR:?set DESTDIR}"
sha=b5291bc4e6d69ebbd3da3800c5bf4a70f19bb92679b23e09b3b612c1e648d1ff
url=https://github.com/dbry/WavPack/releases/download/5.9.0/wavpack-5.9.0.tar.xz
recipe=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_HOST_CC
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src"
if [ -n "${WAVPACK_SRC:-}" ]; then
    cp -- "$WAVPACK_SRC" "$work/upstream.tar.xz"
else
    curl --proto '=https' -fL "$url" -o "$work/upstream.tar.xz"
fi
printf '%s  %s\n' "$sha" "$work/upstream.tar.xz" | sha256sum -c -
python3 - "$work/upstream.tar.xz" "$work/src" <<'PY'
import sys,tarfile
from pathlib import PurePosixPath
root="wavpack-5.9.0"
with tarfile.open(sys.argv[1]) as archive:
    for m in archive.getmembers():
        if not (m.name==root or m.name.startswith(root+"/")) or not(m.isdir() or m.isfile()) or '..' in PurePosixPath(m.name).parts:
            raise ValueError(f"unexpected release member {m.name}")
    archive.extractall(sys.argv[2],filter="data")
PY
cat > "$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
chmod 755 "$work/target-cc"
cd "$work/src/wavpack-5.9.0"
patch -p1 < "$recipe/patches/0001-config-sub-dunit.patch"
[ "$(./config.sub x86_64-unknown-dunit)" = x86_64-unknown-dunit ]
PKG_CONFIG=false CC="$work/target-cc" \
AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" RANLIB=ranlib \
CFLAGS='-O2 -ffunction-sections -fdata-sections -U__linux__ -U__linux -Ulinux' \
./configure --build="$(./config.guess)" --host=x86_64-unknown-dunit --prefix=/system \
  --enable-option-checking=fatal --enable-static --disable-shared --disable-rpath \
  --disable-apps --disable-asm --disable-threads --disable-dsd --disable-legacy
if grep '^DEFS = ' Makefile | grep -Eq -- '-D(OPT_ASM_|ENABLE_(DSD|THREADS|LEGACY|LIBICONV))'; then
    echo "unexpected disabled feature enabled" >&2; exit 1
fi
make -j"${JOBS:-2}" src/libwavpack.la
install -d "$DESTDIR/system/lib" "$DESTDIR/system/include/wavpack" "$DESTDIR/system/share/licenses/wavpack"
install -m 644 src/.libs/libwavpack.a "$DESTDIR/system/lib/libwavpack.a"
install -m 644 include/wavpack.h "$DESTDIR/system/include/wavpack/wavpack.h"
install -m 644 COPYING "$DESTDIR/system/share/licenses/wavpack/COPYING"
# Retain copyright notices including Conifer and MMX attribution alongside BSD license.
python3 - "$DESTDIR/system/share/licenses/wavpack/SOURCE-NOTICES.txt" <<'PY'
from pathlib import Path
import sys
out=[]
for src in sorted(list(Path('src').glob('*.[ch]'))+[Path('include/wavpack.h')]):
    text=src.read_text(encoding='utf-8',errors='strict').splitlines()
    if text[0].startswith('/'):
        header=[]
        for line in text:
            if not line.startswith('//'):break
            header.append(line)
        if any('Copyright' in line for line in header):
            out.extend([str(src),*header,''])
Path(sys.argv[1]).write_text('\n'.join(out)+'\n')
PY
if [ -n "${WAVPACK_CONFIG_PROOF:-}" ]; then
    install -d "$WAVPACK_CONFIG_PROOF"
    grep -E '^DEFS = |^LIBTHREAD = |^LIBICONV = |^host = |^host_cpu = |^host_os = ' Makefile >"$WAVPACK_CONFIG_PROOF/features.txt"
    install -m 644 config.log "$WAVPACK_CONFIG_PROOF/"
fi
