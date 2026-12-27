#!/bin/sh
# Native scalar Graphene + upstream GObject boxed types; no introspection/SIMD.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC}"
: "${DESTDIR:?set DESTDIR}"
: "${DUNIT_GRAPHENE_DEPS:?set DUNIT_GRAPHENE_DEPS to the verified merged target stage}"
recipe=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
DUNIT_GRAPHENE_DEPS=$(CDPATH= cd -- "$DUNIT_GRAPHENE_DEPS" && pwd)
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DESTDIR=$(realpath -m "$DESTDIR")
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
printf '%s  %s\n' f183d7fbd4167e97367371052d25b981a6a42ed90935dd73ff5d8c8ce6297bbc "$DUNIT_SYSROOT/lib/libc.a" | sha256sum -c -
export CC="$DUNIT_NATIVE_CC" PKG_CONFIG_PATH=
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/graphene-1.10.8" "$work/deps"
# Copy only the exact independently qualified target inputs. No host paths,
# unrelated package lookups or pre-existing build outputs enter this stage.
python3 - "$recipe/inputs.sha256" "$DUNIT_GRAPHENE_DEPS" "$work/deps" <<'PYTHON'
import hashlib, pathlib, sys
manifest, source, dest = map(pathlib.Path, sys.argv[1:])
for line in manifest.read_text().splitlines():
    digest, rel = line.split("  ", 1)
    path=pathlib.Path(rel)
    if path.is_absolute() or ".." in path.parts or path.parts[0] != "system":
        raise SystemExit("invalid dependency path")
    inp=source/path
    if not inp.is_file() or inp.is_symlink() or inp.resolve() != inp:
        raise SystemExit("expected ordinary target dependency: "+rel)
    data=inp.read_bytes()
    if hashlib.sha256(data).hexdigest()!=digest:
        raise SystemExit("target dependency digest mismatch: "+rel)
    out=dest/path
    out.parent.mkdir(parents=True,exist_ok=True)
    out.write_bytes(data)
PYTHON
export PKG_CONFIG_SYSROOT_DIR="$work/deps"
export PKG_CONFIG_LIBDIR="$work/deps/system/lib/pkgconfig"
[ "$(pkg-config --modversion gobject-2.0)" = 2.90.3 ]
[ "$(pkg-config --modversion glib-2.0)" = 2.90.3 ]
[ "$(pkg-config --modversion libffi-call)" = 3.8.3 ]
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
pkg_config_libdir = '$work/deps/system/lib/pkgconfig'
sys_root = '$work/deps'
[built-in options]
c_args = ['-U__linux__', '-U__linux', '-Ulinux', '-D__dunit__']
CROSS
meson setup "$work/build" "$work/graphene-1.10.8" --cross-file "$work/cross.ini" \
    --wrap-mode=nofallback --prefix=/system --libdir=lib --buildtype=release --default-library=static \
    -Dgobject_types=true -Dintrospection=disabled -Dgcc_vector=false -Dsse2=false \
    -Darm_neon=false -Dtests=false -Dinstalled_tests=false -Dgtk_doc=false
meson compile -C "$work/build" -j "${JOBS:-2}"
DESTDIR="$DESTDIR" meson install -C "$work/build" --no-rebuild
install -d "$DESTDIR/system/share/licenses/graphene"
install -m 644 "$work/graphene-1.10.8/LICENSE.txt" "$DESTDIR/system/share/licenses/graphene/"

# Upstream treats missing GObject as optional even when requested: in this
# explicit integration profile that would be an incomplete build, not success.
test -f "$DESTDIR/system/include/graphene-1.0/graphene-gobject.h"
test -f "$DESTDIR/system/lib/pkgconfig/graphene-gobject-1.0.pc"
nm -g --defined-only "$DESTDIR/system/lib/libgraphene-1.0.a" | grep -q ' T graphene_point_get_type$'
