#!/bin/sh
# Native scalar Graphene math types; no GObject/introspection or SIMD profile.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC}"
: "${DESTDIR:?set DESTDIR}"
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DESTDIR=$(realpath -m "$DESTDIR")
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
export CC="$DUNIT_NATIVE_CC" PKG_CONFIG_PATH=
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/graphene-1.10.8" "$work/pkgconfig-empty"
rev=4e2578450809c2099400cf85caf18eafcd7100aa
if [ -n "${GRAPHENE_SRC:-}" ]; then
    repo=$GRAPHENE_SRC
else
    git clone --depth 1 --branch 1.10.8 https://github.com/ebassi/graphene.git "$work/upstream"
    repo=$work/upstream
fi
[ "$(git -C "$repo" rev-parse --verify "$rev^{commit}")" = "$rev" ]
git -C "$repo" archive "$rev" | tar -xf - -C "$work/graphene-1.10.8"
cat > "$work/cross.ini" <<CROSS
[binaries]
c = '$DUNIT_SYSROOT/bin/dunit-cc'
ar = 'ar'
strip = 'strip'
pkg-config = 'pkg-config'
[host_machine]
system = 'dunit'
cpu_family = 'x86_64'
cpu = 'x86_64'
endian = 'little'
[properties]
needs_exe_wrapper = true
pkg_config_libdir = '$work/pkgconfig-empty'
[built-in options]
c_args = ['-U__linux__', '-U__linux', '-Ulinux', '-D__dunit__']
CROSS
meson setup "$work/build" "$work/graphene-1.10.8" --cross-file "$work/cross.ini" \
    --wrap-mode=nofallback --prefix=/system --libdir=lib --buildtype=release --default-library=static \
    -Dgobject_types=false -Dintrospection=disabled -Dgcc_vector=false -Dsse2=false \
    -Darm_neon=false -Dtests=false -Dinstalled_tests=false -Dgtk_doc=false
meson compile -C "$work/build" -j "${JOBS:-2}"
DESTDIR="$DESTDIR" meson install -C "$work/build" --no-rebuild
install -d "$DESTDIR/system/share/licenses/graphene"
install -m 644 "$work/graphene-1.10.8/LICENSE.txt" "$DESTDIR/system/share/licenses/graphene/"
