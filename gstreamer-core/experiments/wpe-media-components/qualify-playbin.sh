#!/bin/bash
# Add the real upstream playback pipeline plugins. Only the explicit local test uses filesrc.
set -euo pipefail
: "${PROFILE_ROOT:?complete webm-av/build.sh build root}" "${COMPONENT_PREFIX:?qualify.sh prefix DESTDIR}" "${BUILD_ROOT:?new qualifying root}" "${DUNIT_SYSROOT:?}" "${DUNIT_NATIVE_CC:?}" "${DUNIT_BUILTINS:?}" "${FIXTURE_DIR:?previously verified synthetic WebM/reference inputs}"
here=$(cd "$(dirname "$0")" && pwd); mkdir "$BUILD_ROOT"; root=$(realpath "$BUILD_ROOT"); profile=$(realpath "$PROFILE_ROOT"); prefix="$root/prefix"
check(){ printf '%s  %s\n' "$1" "$2" | sha256sum -c -; }
check d42bf158b9f0faeb7d102de462490d09c0979e46570d6015a13bf0d04bfc0832 "$COMPONENT_PREFIX/system/lib/libgstfft-1.0.a"
cp -a "$COMPONENT_PREFIX" "$prefix"; mkdir -p "$root/av" "$root/wpe-media-components"
# Preserve the same source/build relative display name embedded by upstream's diagnostic macros.
cp -a "$profile/gst-plugins-base-1.28.10" "$root/av/"
b="$root/wpe-media-components/playback-build"; src="$root/av/gst-plugins-base-1.28.10"
export CC="$profile/core/native-cc" PATH="$profile/core/host-tools:$PATH" PKG_CONFIG_PATH=
unset PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
python3 - "$profile/cross.ini" "$root/cross.ini" "$profile/prefix" "$prefix" <<'PY'
from pathlib import Path
import sys
a,b,c,d=sys.argv[1:]; s=Path(a).read_text(); assert c in s; Path(b).write_text(s.replace(c,d))
PY
meson setup "$b" "$src" --cross-file "$root/cross.ini" --native-file "$profile/core/build-machine.ini" --wrap-mode=nofallback --prefix=/system --libdir=lib --buildtype=release --default-library=static -Dauto_features=disabled -Dorc=disabled -Dgl=disabled -Ddrm=disabled -Dopus=enabled -Dapp=enabled -Dplayback=enabled -Dtypefind=enabled -Daudioconvert=enabled -Daudioresample=enabled -Dvideoconvertscale=enabled -Dvolume=enabled
ninja -C "$b" -j2 gst/{audioconvert/libgstaudioconvert,audioresample/libgstaudioresample,videoconvertscale/libgstvideoconvertscale,volume/libgstvolume,typefind/libgsttypefindfunctions,playback/libgstplayback}.a
python3 "$here/stage-extra.py" "$b" "$prefix" audioconvert audioresample videoconvertscale volume typefindfunctions playback
export PKG_CONFIG_SYSROOT_DIR="$prefix" PKG_CONFIG_LIBDIR="$prefix/system/lib/pkgconfig:$prefix/system/lib/gstreamer-1.0/pkgconfig"
pkgs='gstcoreelements gstapp gstmatroska gstopus gstvpx gstaudioconvert gstaudioresample gstvideoconvertscale gstplayback gstvolume gsttypefindfunctions gio-2.0'
"$DUNIT_SYSROOT/bin/dunit-cc" -std=gnu11 -O2 -Wall -U__linux__ -U__linux -Ulinux -D__dunit__ -DGST_STATIC_COMPILATION -I"$profile/core/compiler-include" $(pkg-config --cflags $pkgs) "$here/playbin.c" -Wl,--gc-sections,-Map="$root/playbin.map" -Wl,--start-group $(pkg-config --static --libs $pkgs) -Wl,--end-group -o "$root/gstplay"
test -z "$(nm -u "$root/gstplay")" || exit 1
if grep -Eq '^LOAD /usr/.*(\.a|\.o)$|^/usr/.*\.a\(' "$root/playbin.map"; then echo 'host library contamination' >&2;exit 1; fi
nm "$root/gstplay" > "$root/symbols.txt"
if grep -Eq ' _priv_gst_plugin_loader_funcs$| gst_plugin_loader_spawn$| gst_install_plugins_spawn_child$' "$root/symbols.txt"; then echo 'unexpected plugin loader'; exit 1; fi
mkdir -p "$root/overlay/app" "$root/overlay/tmp/gst-av"; cp "$root/gstplay" "$root/overlay/app/"; cp "$FIXTURE_DIR"/{vp8.webm,vp9.webm,vp8.yuv,vp9.yuv,ref.pcm} "$root/overlay/tmp/gst-av/"
