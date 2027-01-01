#!/bin/sh
# A native-only Dunit development candidate; DOES NOT ship a media player.
set -eu
: "${DUNIT_SYSROOT:?}" "${DUNIT_NATIVE_CC:?}" "${DUNIT_DEPS:?native dependency DESTDIR}" "${GST_SRC:?path to official tar.xz}" "${GST_WORK:?new build workspace}" "${GLIB_MKENUMS:?host glib-mkenums from GLib 2.90.3}" "${GLIB_GENMARSHAL:?host glib-genmarshal}" "${DUNIT_BUILTINS:?native compiler-rt builtins}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_BUILTINS
work=$(realpath -m "$GST_WORK"); mkdir "$work"; mkdir "$work/src"
printf '%s  %s\n' 041320e1889a998af84084546dbc4028d977727c4b9e247e67b6716dc0e597f8 "$GST_SRC" | sha256sum -c -
printf '%s  %s\n' 1781852ffdd8316e5cbb65e7d57aafc68432c6c9ed6ae3caa4c611d6e63a0425 "$DUNIT_DEPS/system/lib/libglib-2.0.a" | sha256sum -c -
printf '%s  %s\n' 4bbaaedbfb4cdd11cebdf06dc6d934dc35dba4872559df7acd0986352260cf9d "$DUNIT_DEPS/system/lib/libgobject-2.0.a" | sha256sum -c -
printf '%s  %s\n' 510e2761d5daef95e1471638cc59062e848461755715c26cb8be0c2113fb8030 "$DUNIT_BUILTINS" | sha256sum -c -
tar xf "$GST_SRC" --strip-components=1 -C "$work/src"
for p in "$here"/patches/*.patch; do (cd "$work/src"; patch -p1 < "$p"); done
# The official SDK wrapper obtains the runtime via -print-libgcc-file-name.
# Resolve that query to the recovered, native target compiler-rt, NOT host libgcc.
cat >"$work/native-cc" <<'CC'
#!/bin/sh
if [ "$#" -eq 1 ] && [ "$1" = -print-libgcc-file-name ]; then
  printf '%s\n' "$DUNIT_BUILTINS"; exit 0
fi
exec "$DUNIT_NATIVE_CC" "$@"
CC
chmod 755 "$work/native-cc"
export CC="$work/native-cc" PKG_CONFIG_PATH=
# Same compiler-owned target-independent C11 intrinsic header as the Dunit ffmpeg port.
# Never add a host include search directory (the native SDK lacks this header).
header=$("${DUNIT_HOST_CC:-cc}" -print-file-name=include)/stdatomic.h
printf '%s  %s\n' 0aefe7b9013b2fcb7020c41e97d03ff11439d9a0d5bc27bf1233cbd091283ac0 "$header" | sha256sum -c -
mkdir "$work/compiler-include"; cp "$header" "$work/compiler-include/"
header=$("${DUNIT_HOST_CC:-cc}" -print-file-name=include)/cpuid.h
printf '%s  %s\n' 76d13c40a7d9bd8bd3f647aeb6ff2b4ef2b609929eee73993040d6c988073c91 "$header" | sha256sum -c -
cp "$header" "$work/compiler-include/"
cat >"$work/cross.ini" <<CROSS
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
pkg_config_libdir = '$DUNIT_DEPS/system/lib/pkgconfig'
sys_root = '$DUNIT_DEPS'
[built-in options]
c_args = ['-I$work/compiler-include', '-U__linux__', '-U__linux', '-Ulinux', '-D__dunit__', '-ffunction-sections', '-fdata-sections']
c_link_args = ['-Wl,--gc-sections']
CROSS
cat >"$work/build-machine.ini" <<NATIVE
[binaries]
glib-mkenums = '$GLIB_MKENUMS'
glib-genmarshal = '$GLIB_GENMARSHAL'
NATIVE
mkdir "$work/host-tools"
ln -s "$GLIB_MKENUMS" "$work/host-tools/glib-mkenums"
ln -s "$GLIB_GENMARSHAL" "$work/host-tools/glib-genmarshal"
export PATH="$work/host-tools:$PATH"
meson setup "$work/build" "$work/src" --cross-file "$work/cross.ini" --native-file "$work/build-machine.ini" --wrap-mode=nofallback \
  --prefix=/system --libdir=lib --buildtype=release --default-library=static -Dauto_features=disabled \
  -Dgst_parse=false -Dregistry=false -Doption-parsing=false -Dgst_debug=false -Dtracer_hooks=false \
  -Dgstreamer-static-full=true -Ddunit_static_plugins=true
ninja -C "$work/build" -j "${JOBS:-2}" gst/libgstreamer-1.0.a libs/gst/base/libgstbase-1.0.a plugins/elements/libgstcoreelements.a
python3 "$here/stage.py" "$work" "${DESTDIR:?set a new staging root}"
