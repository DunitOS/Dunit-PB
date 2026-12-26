#!/bin/sh
# Native target static tree, stdout-only names/types listing.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DESTDIR:?set DESTDIR}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
url=https://github.com/Old-Man-Programmer/tree.git
commit=1a41b51bea1cec4109eb9f726370449b384b4576
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_HOST_CC
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
recipe_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src"
if [ -n "${TREE_SOURCE:-}" ]; then
 source_dir=$TREE_SOURCE
else
 source_dir=$work/upstream
 git clone --no-checkout -- "$url" "$source_dir"
fi
[ "$(git -C "$source_dir" rev-parse "$commit^{commit}")" = "$commit" ]
git -C "$source_dir" archive "$commit" | tar -xf - -C "$work/src"
git -C "$work/src" apply --check "$recipe_dir/patches/0001-native-readonly-listing.patch"
git -C "$work/src" apply "$recipe_dir/patches/0001-native-readonly-listing.patch"
cat >"$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
chmod 755 "$work/target-cc"
(
 cd "$work/src"
 make -j"${JOBS:-2}" tree CC="$work/target-cc" \
   CFLAGS='-O2 -std=c11 -ffunction-sections -fdata-sections -DDUNIT_NATIVE_PORT -U__linux__ -U__linux -Ulinux' \
   CPPFLAGS='-DLARGEFILE_SOURCE -D_FILE_OFFSET_BITS=64' \
   LDFLAGS='-static -Wl,--gc-sections'
)
install -d "$DESTDIR/app" "$DESTDIR/system/share/licenses/tree"
install -m 755 "$work/src/tree" "$DESTDIR/app/tree"
install -m 644 "$work/src/LICENSE" "$DESTDIR/system/share/licenses/tree/LICENSE"
