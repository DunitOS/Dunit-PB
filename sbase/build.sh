#!/bin/sh
# Build only this declared, verified subset from the exact upstream MIT commit.
# DUNIT_SYSROOT: prepared native Dunit musl SDK; DESTDIR: package staging root.
# DUNIT_NATIVE_CC: OS-owned baseline ISA host compiler wrapper (dunit-native-cc).
# SBASE_SRC: optional cached Git checkout containing the pinned public commit.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT to the native Dunit musl SDK}"
: "${DESTDIR:?set DESTDIR to an isolated package staging root}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
rev=52f075d1fbaea818ae220cf90f800cde38d7fe44
url=https://git.suckless.org/sbase
commands='cat head tail wc grep basename'
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
export DUNIT_SYSROOT DUNIT_NATIVE_CC
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_HOST_CC
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src"
if [ -n "${SBASE_SRC:-}" ]; then
    upstream=$SBASE_SRC
else
    git clone --no-checkout "$url" "$work/upstream"
    upstream=$work/upstream
fi
[ "$(git -C "$upstream" rev-parse --verify "$rev^{commit}")" = "$rev" ]
git -C "$upstream" archive "$rev" | tar -xf - -C "$work/src"
# Do not let make's own command-line CC recursively invoke dunit-cc.
cat > "$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
chmod 755 "$work/target-cc"
make -C "$work/src" -j"${JOBS:-2}" CC="$work/target-cc" \
    AR="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" RANLIB=ranlib \
    CFLAGS='-O2 -ffunction-sections -fdata-sections' LDFLAGS='-static -Wl,--gc-sections' \
    $commands
install -d "$DESTDIR/app" "$DESTDIR/system/share/licenses/sbase"
for cmd in $commands; do
    install -m 755 "$work/src/$cmd" "$DESTDIR/app/$cmd"
done
install -m 644 "$work/src/LICENSE" "$DESTDIR/system/share/licenses/sbase/LICENSE"
