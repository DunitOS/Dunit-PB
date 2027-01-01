#!/bin/bash
# Distinct private DEVELOPMENT profile, separate prefix from the qualified core-only PB package.
set -euo pipefail
: "${BUILD_ROOT:?new private root (must not exist)}" "${SOURCE_DIR:?three official 1.28.10 archives}" "${DUNIT_DEPS:?native GLib/GObject/GIO with their dependencies}" "${DUNIT_VPX_STAGE:?decoder-only libvpx DESTDIR}" "${DUNIT_OPUS_STAGE:?native Opus DESTDIR}"
: "${DUNIT_SYSROOT:?}" "${DUNIT_NATIVE_CC:?}" "${DUNIT_BUILTINS:?}" "${GLIB_MKENUMS:?}" "${GLIB_GENMARSHAL:?}"
HERE=$(cd "$(dirname "$0")" && pwd); A=$(realpath -m "$BUILD_ROOT"); mkdir "$A"; P="$A/prefix"
check(){ printf '%s  %s\n' "$1" "$2" | sha256sum -c -; }
check a05aeda89b7fe753b385ec448e10de9686bff967794f3994854a5ade011a4cf8 "$DUNIT_VPX_STAGE/system/lib/libvpx.a"
check b7a6e20ea163d19ea5791500b7323f29737e8b5b24c69e9fe532b0bc91533449 "$DUNIT_OPUS_STAGE/system/lib/libopus.a"
export GST_SRC="$SOURCE_DIR/gstreamer-1.28.10.tar.xz" GST_WORK="$A/core" DESTDIR="$A/core-stage"
export DUNIT_DEPS DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_BUILTINS GLIB_MKENUMS GLIB_GENMARSHAL
export JOBS=${JOBS:-2}
sh "$HERE/core/build.sh"
mkdir -p "$P/system"; for d in "$DUNIT_DEPS" "$DUNIT_VPX_STAGE" "$DUNIT_OPUS_STAGE" "$DESTDIR"; do cp -a "$d/system/." "$P/system/"; done
export CC="$A/core/native-cc" PATH="$A/core/host-tools:$PATH" PKG_CONFIG_PATH=
# Same target compiler/machine properties, now find the staged native core and codec dependencies.
python3 - "$A/core/cross.ini" "$A/cross.ini" "$DUNIT_DEPS" "$P" <<'PY'
import sys,pathlib
i,o,d,p=sys.argv[1:]; pathlib.Path(o).write_text(pathlib.Path(i).read_text().replace(d+"/system/lib/pkgconfig",p+"/system/lib/pkgconfig").replace("sys_root = '"+d+"'","sys_root = '"+p+"'"))
PY
opt=(--cross-file "$A/cross.ini" --native-file "$A/core/build-machine.ini" --wrap-mode=nofallback --prefix=/system --libdir=lib --buildtype=release --default-library=static -Dauto_features=disabled -Dorc=disabled)
for n in base good; do
  src="$A/gst-plugins-$n-1.28.10"; bld="$A/build-$n"; pkg="gst-plugins-$n-1.28.10.tar.xz"
  sha=b8794b37bf24ab961444a32e4584d80718ef46f6172b5894a1cff472703520ab
  [ "$n" = base ] || sha=1d5b4eadb355abebc73007431040802697331f50800b301369dcdbe1435ecd80
  check "$sha" "$SOURCE_DIR/$pkg"; mkdir "$src"; tar xf "$SOURCE_DIR/$pkg" -C "$src" --strip-components=1
  for patchfile in "$HERE/$n/patches/"*.patch; do (cd "$src"; patch -p1 < "$patchfile"); done
  if [ "$n" = base ]; then
    meson setup "$bld" "$src" "${opt[@]}" -Dgl=disabled -Ddrm=disabled -Dopus=enabled -Dapp=enabled
    ninja -C "$bld" -j "$JOBS" gst-libs/gst/{allocators/libgstallocators,tag/libgsttag,audio/libgstaudio,video/libgstvideo,pbutils/libgstpbutils,riff/libgstriff,app/libgstapp}-1.0.a gst/app/libgstapp.a ext/opus/libgstopus.a
  else
    meson setup "$bld" "$src" "${opt[@]}" -Dasm=disabled -Dmatroska=enabled -Dvpx=enabled
    ninja -C "$bld" -j "$JOBS" ext/vpx/libgstvpx.a gst/matroska/libgstmatroska.a
  fi
  python3 "$HERE/tests/stage-av.py" "$bld" "$P"
done
export PKG_CONFIG_SYSROOT_DIR="$P" PKG_CONFIG_LIBDIR="$P/system/lib/pkgconfig:$P/system/lib/gstreamer-1.0/pkgconfig"
PKGS='gstcoreelements gstmatroska gstvpx gstopus gio-2.0'
mkdir "$A/out"
"$DUNIT_SYSROOT/bin/dunit-cc" -std=gnu11 -O2 -Wall -U__linux__ -U__linux -Ulinux -D__dunit__ -DGST_STATIC_COMPILATION \
    -I"$A/core/compiler-include" $(pkg-config --cflags $PKGS) "$HERE/tests/media.c" \
    -Wl,--gc-sections,-Map="$A/out/gstav.map" -Wl,--start-group $(pkg-config --static --libs $PKGS) -Wl,--end-group -o "$A/out/gstav"
test -z "$(nm -u "$A/out/gstav")"
! grep -Eq '^LOAD /usr/.*(\.a|\.o)$|^/usr/.*\.a\(' "$A/out/gstav.map"
nm "$A/out/gstav" > "$A/out/symbols.txt"
! grep -Eq ' _priv_gst_plugin_loader_funcs$| gst_plugin_loader_spawn$| gst_install_plugins_spawn_child$' "$A/out/symbols.txt"
if [ "${DUNIT_TEST_HDA:-0}" = 1 ]; then
    # Compile a separate ordinary application. Never install this into a browser/content sandbox.
    cp "$HERE/tests/media.c" "$A/out/device.c"
    patch "$A/out/device.c" < "$HERE/tests/ordinary-device-output.patch"
    "$DUNIT_SYSROOT/bin/dunit-cc" -std=gnu11 -O2 -Wall -U__linux__ -U__linux -Ulinux -D__dunit__ -DGST_STATIC_COMPILATION \
        -I"$A/core/compiler-include" $(pkg-config --cflags $PKGS) "$A/out/device.c" \
        -Wl,--gc-sections,-Map="$A/out/gsthda.map" -Wl,--start-group $(pkg-config --static --libs $PKGS) -Wl,--end-group -o "$A/out/gsthda"
    test -z "$(nm -u "$A/out/gsthda")"
    ! grep -Eq '^LOAD /usr/.*(\.a|\.o)$|^/usr/.*\.a\(' "$A/out/gsthda.map"
fi
